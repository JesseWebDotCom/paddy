// Paddy: a touch screen for Bambu Lab printers, in one small program.
// Unofficial. Not affiliated with or endorsed by Bambu Lab.
package main

import (
	"context"
	"crypto/tls"
	"embed"
	"flag"
	"fmt"
	"github.com/JesseWebDotCom/paddy/internal/spools"
	"io/fs"
	"log"
	"net"
	"net/http"
	"os"
	"os/signal"
	"path/filepath"
	"strconv"
	"strings"
	"sync/atomic"
	"syscall"
	"time"
	_ "time/tzdata" // zone names work in a bare container too

	"github.com/JesseWebDotCom/paddy/internal/audit"
	"github.com/JesseWebDotCom/paddy/internal/auth"
	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/certpin"
	"github.com/JesseWebDotCom/paddy/internal/demo"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/ftps"
	"github.com/JesseWebDotCom/paddy/internal/hamqtt"
	"github.com/JesseWebDotCom/paddy/internal/history"
	"github.com/JesseWebDotCom/paddy/internal/library"
	"github.com/JesseWebDotCom/paddy/internal/mdns"
	"github.com/JesseWebDotCom/paddy/internal/mqtt"
	"github.com/JesseWebDotCom/paddy/internal/notify"
	"github.com/JesseWebDotCom/paddy/internal/people"
	"github.com/JesseWebDotCom/paddy/internal/queue"
	"github.com/JesseWebDotCom/paddy/internal/server"
	"github.com/JesseWebDotCom/paddy/internal/settings"
	"github.com/JesseWebDotCom/paddy/internal/snap"
	"github.com/JesseWebDotCom/paddy/internal/timelapse"
	"github.com/JesseWebDotCom/paddy/internal/tlsgen"
	"github.com/JesseWebDotCom/paddy/internal/version"
	"github.com/JesseWebDotCom/paddy/internal/watch"
	"github.com/JesseWebDotCom/paddy/internal/webpush"
)

//go:embed web
var webFS embed.FS

func env(k, d string) string {
	if v := os.Getenv(k); v != "" {
		return v
	}
	return d
}

// stopSignals end the program the clean way. docker stop and systemd send SIGTERM, a terminal sends Ctrl-C.
var stopSignals = []os.Signal{os.Interrupt, syscall.SIGTERM}

// newHTTPServer limits how long a client may take to send its request line and headers, and how long an idle connection may
// stay open. There is no read or write limit on purpose: the camera, the event stream and uploads stay open for a long time.
func newHTTPServer(addr string, h http.Handler) *http.Server {
	return &http.Server{Addr: addr, Handler: h, ReadHeaderTimeout: 10 * time.Second, IdleTimeout: 120 * time.Second}
}

// links are the parts that are built after the printer connection is set up but must hear about its changes. They are published once,
// when they are complete, with atomic pointers: a report that arrives earlier skips them instead of racing with their setup.
type links struct {
	srv atomic.Pointer[server.Server]
	ha  atomic.Pointer[hamqtt.Bridge]
}

func (l *links) publish(srv *server.Server, ha *hamqtt.Bridge) {
	l.ha.Store(ha)
	l.srv.Store(srv)
}

// makeChanged returns what runs whenever the printer's state changes: it records history, sends alerts and wakes the open screens.
func makeChanged(lk *links, book *spools.Book, store *bambu.Store, det *events.Detector, hist *history.Store, nt *notify.Notifier, pp *people.Store) func() {
	return func() {
		srv, ha := lk.srv.Load(), lk.ha.Load()
		snapNow := store.Snapshot()
		if srv != nil {
			srv.Notify() // the screens first: history, alerts and the rest follow
		}
		hist.Tick(snapNow)
		if srv != nil {
			srv.PrintTick(snapNow)
		}
		for _, e := range det.Observe(store.Snapshot()) {
			hist.Handle(e)
			if srv != nil {
				srv.PrintEvent(e, snapNow)
			}
			if srv != nil && (e.Type == events.Done || e.Type == events.Failed || e.Type == events.Runout) {
				go srv.Capture(string(e.Type), e.Job) // a photo of how it ended
			}
			nt.Handle(e)
			if e.Type == events.Done && srv != nil { // a finished print is counted on the spool that fed it, with the job's own filament grams
				for _, t := range snapNow.Trays {
					if t.Active && t.Spool != "" {
						book.Used(t.Spool, srv.JobGrams(snapNow))
					}
				}
			}
			if e.Type == events.Started && !e.Resumed {
				pp.NewPrint() // a new print: nobody has asked for alerts yet
				// A print that is already well along was started before Paddy (re)started: the question was asked or
				// dismissed then, so a server restart must not bring it back.
				fresh := snapNow.Percent <= 2 && snapNow.Layer <= 3 && !nt.Shared() // one shared alert address: never ask per print
				store.SetPrint(strconv.FormatInt(e.At.Unix(), 10), fresh)
			}
		}
		if ha != nil {
			ha.Notify() // after the events, so the bridge sees the new state
		}
		if srv != nil {
			srv.Notify() // and the screens again, now with the history and print marks the events just wrote
		}
	}
}

// haWarning says what protects the Home Assistant commands. The broker is trusted: whoever may publish to paddy/<id>/cmd/ can pause,
// stop or switch the light, so the broker needs rules (ACLs) for that topic, and the link should use TLS.
func haWarning(broker string, useTLS bool) string {
	w := "Home Assistant commands (pause, resume, stop, light) are accepted from anyone who can publish to " + broker + " on the topics paddy/<id>/cmd/. Give those topics a rule on the broker so only Home Assistant may publish to them."
	if !useTLS {
		w += " This link is not encrypted: add --ha-tls if your broker has TLS."
	}
	return w
}

// runMCP is `paddy mcp`: Model Context Protocol over standard input and output, for programs (Claude Desktop, Claude Code) that start a
// command. It forwards to a running Paddy and needs that Paddy's address and token (Settings, AI Watch shows both).
func runMCP(args []string) {
	fs := flag.NewFlagSet("mcp", flag.ExitOnError)
	base := fs.String("url", env("PADDY_URL", "http://127.0.0.1:8080"), "address of the running Paddy")
	token := fs.String("token", "", "the token from Settings, AI Watch (or set PADDY_MCP_TOKEN, or use --data on the Paddy's own machine)")
	data := fs.String("data", env("PADDY_DATA", ""), "the Paddy data folder, to read the token from")
	fs.Parse(args)
	t := *token
	if t == "" {
		t = os.Getenv("PADDY_MCP_TOKEN")
	}
	if t == "" && *data != "" {
		t = watch.TokenFrom(*data)
	}
	if t == "" {
		fmt.Fprintln(os.Stderr, "paddy mcp needs the token: pass --token, set PADDY_MCP_TOKEN, or pass --data with the Paddy data folder.")
		os.Exit(2)
	}
	if err := watch.ServeStdio(os.Stdin, os.Stdout, *base, t, nil); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}

func main() {
	if len(os.Args) > 1 && os.Args[1] == "mcp" {
		runMCP(os.Args[2:])
		return
	}
	listen := flag.String("listen", env("PADDY_LISTEN", ":8080"), "address to serve the touch UI on")
	ip := flag.String("printer", env("PADDY_PRINTER_IP", ""), "printer IP address")
	serial := flag.String("serial", env("PADDY_SERIAL", ""), "printer serial number")
	code := flag.String("code", env("PADDY_ACCESS_CODE", ""), "printer LAN access code")
	model := flag.String("model", env("PADDY_MODEL", "P1S"), "printer model: "+strings.Join(modelKeys(), ", "))
	cert := flag.String("cert", env("PADDY_CERT", ""), "TLS certificate file (serves https; lets phones install the app)")
	key := flag.String("key", env("PADDY_KEY", ""), "TLS key file")
	data := flag.String("data", env("PADDY_DATA", "paddy-data"), "folder for the PIN, signed-in screens and the https certificate")
	pin := flag.String("pin", env("PADDY_PIN", ""), "sign-in PIN, 6 to 12 digits (made for you the first time if empty)")
	noAuth := flag.Bool("no-auth", false, "turn sign-in OFF: anyone who can reach this address can control the printer")
	allowHost := flag.String("allow-host", env("PADDY_ALLOW_HOST", ""), "with --no-auth: extra host names this server answers to, comma separated (for a name behind a reverse proxy)")
	https := flag.Bool("https", false, "serve https with a self-signed certificate made in the data folder")
	name := flag.String("name", env("PADDY_NAME", ""), "what to call the printer on screen (default: the model)")
	noMDNS := flag.Bool("no-mdns", false, "do not advertise this server as _paddy._tcp on the local network (the Tab5 app finds the server that way)")
	mdnsName := flag.String("mdns-name", env("PADDY_MDNS_NAME", "Paddy"), "name to advertise on the local network")
	ntfy := flag.String("ntfy", env("PADDY_NTFY_URL", ""), "send alerts (done, failed, runout, low filament, offline) to this ntfy topic URL")
	bark := flag.String("bark", env("PADDY_BARK_URL", ""), "send failures, runouts, AI Watch alerts and safety alerts to this bark-router /notify address (Bark push to your phone)")
	barkLink := flag.String("bark-link", env("PADDY_BARK_LINK", ""), "with --bark: the web address a tapped push opens (this server's address)")
	webhook := flag.String("webhook", env("PADDY_WEBHOOK_URL", ""), "send the same alerts as JSON to this URL")
	ntfyBase := flag.String("ntfy-server", env("PADDY_NTFY_SERVER", "https://ntfy.sh"), "ntfy server for people who choose the ntfy alert method (run your own to keep alerts private)")
	viewPIN := flag.String("view-pin", env("PADDY_VIEW_PIN", ""), "optional second PIN (6 to 12 digits): screens that use it can look but not control")
	haBroker := flag.String("ha-broker", env("PADDY_HA_BROKER", ""), "Home Assistant: your MQTT broker (host or host:port); Paddy then appears in Home Assistant by itself")
	haUser := flag.String("ha-user", env("PADDY_HA_USER", ""), "Home Assistant: broker user name (the password is read from PADDY_HA_PASSWORD only)")
	haTLS := flag.Bool("ha-tls", false, "Home Assistant: connect to the broker with TLS")
	showVersion := flag.Bool("version", false, "print the version and exit")
	webDir := flag.String("web-dir", env("PADDY_WEB_DIR", ""), "serve the web app from this folder instead of the copy built in (for developing Paddy)")
	demoMode := flag.Bool("demo", false, "run with a simulated printer (no hardware needed)")
	flag.Parse()
	if *showVersion {
		fmt.Println("Paddy", version.String())
		return
	}

	m, ok := bambu.Models[*model]
	if !ok {
		log.Fatalf("Unknown model %q. Use one of: %s", *model, strings.Join(modelKeys(), ", "))
	}
	web, _ := fs.Sub(webFS, "web")
	if *webDir != "" {
		web = os.DirFS(*webDir)
	}
	store := bambu.NewStore(m.Name)
	book := spools.Open(*data)
	store.OnSpool = book.Seen
	store.SetName(*name)
	store.SetModel(m)
	ctx, cancel := signal.NotifyContext(context.Background(), stopSignals...)
	defer cancel()

	det := events.New()
	if *demoMode {
		demo.SeedHistory(*data)
	}
	hist, herr := history.Open(*data)
	if herr != nil {
		log.Fatalf("Could not open the data folder %s: %v", *data, herr)
	}
	pp, perr := people.Open(*data, *ntfyBase)
	if perr != nil {
		log.Fatalf("Could not open the data folder %s: %v", *data, perr)
	}
	nt := notify.New(*ntfy, *webhook, store.Snapshot().Name)
	nt.BarkDefault, nt.BarkURL, nt.BarkLink = *bark, *bark, *barkLink
	nt.Extra = pp.Targets
	if wp, werr := webpush.Open(*data); werr != nil {
		log.Printf("Phone alerts through the browser are off: %v", werr)
	} else {
		nt.Push, nt.OnPushGone, pp.PushKey = wp, pp.RemovePush, wp.PublicKey()
	}
	var ha *hamqtt.Bridge
	var lk links
	var starters []func() // goroutines that report printer changes start only after the server is built, see below
	alog, aerr := audit.Open(*data)
	sn, serr := snap.Open(*data)
	if aerr != nil || serr != nil {
		log.Fatalf("Could not open the data folder %s: %v %v", *data, aerr, serr)
	}
	lib, lerr := library.Open(*data)
	qu, qerr := queue.Open(*data)
	set, setErr := settings.Open(*data)
	if set != nil {
		nt.SetBark(set.Get().BarkURL) // the address typed in Settings wins over PADDY_BARK_URL
	}
	store.SetAlertsTo(nt.Destination())
	hist.Learned = func() bool { return set != nil && set.Get().LearnedFinish } // "Use my learned finish times": off unless the owner turned it on
	tl, tlerr := timelapse.Open(*data)
	for _, e := range []error{lerr, qerr, setErr, tlerr} {
		if e != nil {
			log.Fatalf("Could not open the data folder %s: %v", *data, e)
		}
	}
	var openFiles func() (server.PrinterFiles, error)
	var srv *server.Server
	changed := makeChanged(&lk, book, store, det, hist, nt, pp)
	var printer server.Printer
	var cam server.Camera
	var demoSim *demo.Sim
	if *demoMode {
		store.SetOnline(true)
		sim := demo.New(func(b []byte) { store.Apply(b); changed() })
		demoSim = sim
		sim.Reset = store.ResetTrays
		sim.Online = func(on bool, problem string) {
			store.SetOnline(on)
			if !on {
				store.SetProblem(problem)
			}
			changed()
		}
		sim.OnScenario = func(name string) {
			if name == "plate-clear" || name == "queue-running" {
				demo.EnsureQueue(qu)
			}
			if srv != nil { // the "ai-*" scenarios show a made-up AI Watch answer; any other name clears it
				srv.SetDemoWatch(name)
				srv.SetDemoIssues(name)
			}
		}
		starters = append(starters, func() { go sim.Run(ctx.Done()) })
		printer = sim
		demoFiles := demo.NewFiles()
		openFiles = func() (server.PrinterFiles, error) { return demoFiles, nil }
		demo.Seed(demo.Stores{Dir: *data, Library: lib, Queue: qu, Snap: sn, Timelapse: tl, Audit: alog, People: pp, Settings: set, Files: demoFiles})
		cam = demo.Camera
		log.Print("Demo mode: simulated printer, no hardware.")
	} else {
		if *ip == "" || *serial == "" || *code == "" {
			log.Fatal("Missing printer details. Set PADDY_PRINTER_IP, PADDY_SERIAL and PADDY_ACCESS_CODE (or use --demo to try it without a printer).")
		}
		// The printer's certificate is self-signed. Paddy saves the one it sees first and refuses a different one later.
		pins := certpin.Open(*data)
		pinned := func(addr string) *tls.Config {
			return &tls.Config{InsecureSkipVerify: true, VerifyPeerCertificate: pins.Verify(addr)} //nolint:gosec // pinned instead
		}
		c := &mqtt.Client{
			Addr: *ip + ":8883", ClientID: fmt.Sprintf("paddy-%d", os.Getpid()),
			Username: "bblp", Password: *code,
			Subscribe: []string{"device/" + *serial + "/report"},
			TLSConfig: pinned(*ip + ":8883"),
		}
		req := "device/" + *serial + "/request"
		c.OnConnect = func() {
			c.Publish(req, bambu.PushAll())
			c.Publish(req, bambu.GetVersion())
		}
		go func() { // a slow resync every 5 minutes (the P1 can lag behind its own state); a failed publish while offline is ignored
			for range time.Tick(5 * time.Minute) {
				c.Publish(req, bambu.PushAll())
			}
		}()
		c.OnMessage = func(_ string, p []byte) {
			if store.Apply(p) {
				changed()
			}
		}
		c.OnState = func(up bool, err error) {
			store.SetOnline(up)
			switch {
			case up:
			case err == mqtt.ErrAuth:
				store.SetProblem("code")
			default:
				store.SetProblem("network")
			}
			changed()
			if err == mqtt.ErrAuth {
				log.Print("The printer refused the access code. Check the access code on the printer screen (Settings, WLAN) and correct PADDY_ACCESS_CODE.")
			} else if err != nil {
				log.Printf("Printer connection: %v", err)
			}
		}
		starters = append(starters, func() { go c.Run(ctx) })
		printer = sender{c, req}
		openFiles = func() (server.PrinterFiles, error) {
			return ftps.DialVerified(*ip+":990", "bblp", *code, nil, pins.Verify(*ip+":990"))
		}
		if m.Camera == "jpeg6000" {
			cam = func(stop <-chan struct{}, f func([]byte)) error {
				return bambu.StreamCameraVerified(*ip+":6000", *code, pins.Verify(*ip+":6000"), stop, f)
			}
		}
	}
	a, fresh, err := auth.New(*data, *pin, *noAuth)
	if err != nil {
		log.Fatalf("Sign-in setup failed: %v", err)
	}
	if err := a.SetViewPIN(*viewPIN); err != nil {
		log.Fatalf("Sign-in setup failed: %v", err)
	}
	a.AllowHosts = strings.Split(*allowHost, ",")
	if *noAuth {
		log.Print("WARNING: sign-in is off. Anyone on this network can pause or stop your printer.")
	}
	if *https && *cert == "" {
		if *cert, *key, err = tlsgen.Ensure(*data); err != nil {
			log.Fatalf("Could not make a certificate: %v", err)
		}
	}
	if !*noMDNS {
		if _, ps, err := net.SplitHostPort(*listen); err == nil {
			if port, err := strconv.Atoi(ps); err == nil {
				info := &mdns.Info{Instance: *mdnsName, Host: mdns.HostName(), Port: port, Text: []string{"v=1", "path=/"}, IPs: mdns.LocalIPs}
				go func() {
					if err := mdns.Run(ctx, info); err != nil {
						log.Printf("Not advertising on the local network: %v. A Tab5 can still use the server address.", err)
					}
				}()
			}
		}
	}
	srv = server.New(store, printer, cam, web)
	srv.Auth = a
	srv.History = hist
	srv.People = pp
	srv.Alerts = nt
	srv.Audit, srv.Snap = alog, sn
	srv.FirmwareDir = filepath.Join(*data, "firmware")
	srv.DataDir = *data
	srv.TestHooks = os.Getenv("PADDY_TEST_HOOKS") == "1"
	srv.EnablePrintJobs(lib, qu, set, tl, openFiles)
	srv.SetPictureCache(*data) // MakerWorld covers are kept here, and only looked up when the owner leaves that switch on
	if ws, err := watch.Open(*data); err == nil {
		srv.EnableWatch(ws) // AI Watch: off until the owner switches it on in Settings
	} else {
		log.Printf("AI Watch is not available: %v", err)
	}
	srv.StartTimelapseSync(ctx)
	if *demoMode {
		srv.ExtraFetchHosts = []string{demo.FetchHost}
		srv.FetchTransport = demo.FetchTransport()
	}
	go srv.RunScheduler(ctx)
	srv.RunHealth(ctx) // the camera and light checks of the Health page
	srv.RunSafety(ctx) // the heat and mechanical watchdogs: no AI, no printer commands
	go srv.RunLightOff(ctx)
	if *haBroker != "" {
		b, herr := hamqtt.New(hamqtt.Config{Broker: *haBroker, Username: *haUser, Password: os.Getenv("PADDY_HA_PASSWORD"), TLS: *haTLS,
			Name: store.Snapshot().Name, Model: "Bambu Lab " + m.Name, Version: version.String()},
			func() hamqtt.State {
				s := store.Snapshot()
				return hamqtt.State{Connected: s.Online, Phase: s.Phase, Percent: s.Percent, MinutesLeft: s.Minutes,
					Nozzle: s.Nozzle.Now, Bed: s.Bed.Now, Job: s.Job, Layer: s.Layer, Light: s.Light}
			},
			func(action string, value int) {
				var cmd []byte
				switch action {
				case "pause":
					cmd = bambu.Pause()
				case "resume":
					cmd = bambu.Resume()
				case "stop":
					cmd = bambu.Stop()
				case "light":
					cmd = bambu.Light(value == 1)
				default:
					return
				}
				if printer.Send(cmd) == nil {
					alog.Add("Home Assistant", "sent "+action)
				}
			})
		if herr != nil {
			log.Fatalf("Home Assistant setup failed: %v", herr)
		}
		ha = b
		go ha.Run(ctx)
		log.Printf("Home Assistant: connecting to the broker at %s", *haBroker)
		log.Print("WARNING: " + haWarning(*haBroker, *haTLS))
	}
	_, port, _ := net.SplitHostPort(*listen)
	srv.Info = server.Info{Port: ":" + port, HTTPS: *cert != "", Started: time.Now(), PrinterIP: *ip, PrinterSerial: *serial}
	handler := srv.Handler()
	if demoSim != nil {
		handler = demo.Handler(demoSim, handler) // only in demo mode: pick a scenario for the fake printer
	}
	// Everything is built: let the printer's reports reach the server and the bridge, then start the sources of those reports.
	lk.publish(srv, ha)
	for _, start := range starters {
		start()
	}
	hs := newHTTPServer(*listen, handler)
	go func() { <-ctx.Done(); hs.Close() }()
	banner(srv.Info, store.Snapshot().Name, m.Name, *demoMode, *noAuth, fresh, *data)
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

// banner prints the branded start-up message: what this is, where to open it.
func banner(in server.Info, name, model string, demo, noAuth bool, freshPIN, dataDir string) {
	tty := false
	if fi, err := os.Stderr.Stat(); err == nil {
		tty = fi.Mode()&os.ModeCharDevice != 0
	}
	c := func(code, t string) string {
		if !tty {
			return t
		}
		return "\x1b[" + code + "m" + t + "\x1b[0m"
	}
	scheme := "http"
	if in.HTTPS {
		scheme = "https"
	}
	f := os.Stderr
	fmt.Fprintf(f, "\n  %s  %s\n", c("1;34", "Paddy")+" "+c("1", version.String()), c("2", "a touch screen for your Bambu Lab printer"))
	fmt.Fprintf(f, "  %s\n\n", c("2", "Unofficial. Not affiliated with or endorsed by Bambu Lab."))
	label := model
	if name != model {
		label = name + " (" + model + ")"
	}
	if demo {
		label += ", simulated"
	}
	fmt.Fprintf(f, "  Printer  %s\n", label)
	fmt.Fprintf(f, "  Open it on any screen:\n")
	for _, a := range server.LANAddrs() {
		fmt.Fprintf(f, "    %s\n", c("1;34", scheme+"://"+a+in.Port))
	}
	fmt.Fprintf(f, "    %s\n", scheme+"://localhost"+in.Port)
	if noAuth {
		fmt.Fprintf(f, "\n  %s\n", c("1;31", "Sign-in is OFF. Anyone on this network can control the printer."))
	} else if freshPIN != "" {
		fmt.Fprintf(f, "\n  Your PIN  %s\n", c("1;34", freshPIN))
		fmt.Fprintf(f, "  Each screen types it once to sign in. It is saved in %s/pin.\n", dataDir)
	} else {
		fmt.Fprintf(f, "\n  Sign-in  your PIN is in %s/pin\n", dataDir)
	}
	if !in.HTTPS {
		fmt.Fprintf(f, "  %s\n", c("2", "Plain http: the PIN crosses your network unencrypted. Use --https or Tailscale."))
	}
	fmt.Fprintln(f)
}
