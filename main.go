// Paddy: a touch screen for Bambu Lab printers, in one small program.
// Unofficial. Not affiliated with or endorsed by Bambu Lab.
package main

import (
	"context"
	"embed"
	"flag"
	"fmt"
	"io/fs"
	"log"
	"net/http"
	"os"
	"os/signal"
	"strings"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/demo"
	"github.com/JesseWebDotCom/paddy/internal/mqtt"
	"github.com/JesseWebDotCom/paddy/internal/server"
)

//go:embed web
var webFS embed.FS

func env(k, d string) string {
	if v := os.Getenv(k); v != "" {
		return v
	}
	return d
}

func main() {
	listen := flag.String("listen", env("PADDY_LISTEN", ":8080"), "address to serve the touch UI on")
	ip := flag.String("printer", env("PADDY_PRINTER_IP", ""), "printer IP address")
	serial := flag.String("serial", env("PADDY_SERIAL", ""), "printer serial number")
	code := flag.String("code", env("PADDY_ACCESS_CODE", ""), "printer LAN access code")
	model := flag.String("model", env("PADDY_MODEL", "P1S"), "printer model: "+strings.Join(modelKeys(), ", "))
	cert := flag.String("cert", env("PADDY_CERT", ""), "TLS certificate file (serves https; lets phones install the app)")
	key := flag.String("key", env("PADDY_KEY", ""), "TLS key file")
	demoMode := flag.Bool("demo", false, "run with a simulated printer (no hardware needed)")
	flag.Parse()

	m, ok := bambu.Models[*model]
	if !ok {
		log.Fatalf("Unknown model %q. Use one of: %s", *model, strings.Join(modelKeys(), ", "))
	}
	web, _ := fs.Sub(webFS, "web")
	store := bambu.NewStore(m.Name)
	ctx, cancel := signal.NotifyContext(context.Background(), os.Interrupt)
	defer cancel()

	var srv *server.Server
	notify := func() {
		if srv != nil {
			srv.Notify()
		}
	}
	var printer server.Printer
	var cam server.Camera
	if *demoMode {
		store.SetOnline(true)
		sim := demo.New(func(b []byte) { store.Apply(b); notify() })
		go sim.Run(ctx.Done())
		printer = sim
		cam = demo.Camera
		log.Print("Demo mode: simulated printer, no hardware.")
	} else {
		if *ip == "" || *serial == "" || *code == "" {
			log.Fatal("Missing printer details. Set PADDY_PRINTER_IP, PADDY_SERIAL and PADDY_ACCESS_CODE (or use --demo to try it without a printer).")
		}
		c := &mqtt.Client{
			Addr: *ip + ":8883", ClientID: fmt.Sprintf("paddy-%d", os.Getpid()),
			Username: "bblp", Password: *code,
			Subscribe: []string{"device/" + *serial + "/report"},
		}
		req := "device/" + *serial + "/request"
		c.OnConnect = func() { c.Publish(req, bambu.PushAll()) }
		c.OnMessage = func(_ string, p []byte) {
			if store.Apply(p) {
				notify()
			}
		}
		c.OnState = func(up bool, err error) {
			store.SetOnline(up)
			notify()
			if err == mqtt.ErrAuth {
				log.Print("The printer refused the access code. Check it on the printer: Settings, WLAN. LAN Only mode and Developer Mode must be on.")
			} else if err != nil {
				log.Printf("Printer connection: %v", err)
			}
		}
		go c.Run(ctx)
		printer = sender{c, req}
		if m.Camera == "jpeg6000" {
			cam = func(stop <-chan struct{}, f func([]byte)) error {
				return bambu.StreamCamera(*ip+":6000", *code, stop, f)
			}
		}
	}
	srv = server.New(store, printer, cam, web)
	hs := &http.Server{Addr: *listen, Handler: srv.Handler()}
	go func() { <-ctx.Done(); hs.Close() }()
	log.Printf("Paddy for Bambu Lab printers (%s) at http://localhost%s", m.Name, *listen)
	var err error
	if *cert != "" && *key != "" {
		err = hs.ListenAndServeTLS(*cert, *key)
	} else {
		err = hs.ListenAndServe()
	}
	if err != nil && ctx.Err() == nil {
		log.Fatal(err)
	}
}

type sender struct {
	c   *mqtt.Client
	req string
}

func (s sender) Send(b []byte) error { return s.c.Publish(s.req, b) }

func modelKeys() []string {
	var k []string
	for key := range bambu.Models {
		k = append(k, key)
	}
	return k
}
