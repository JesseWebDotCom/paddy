package server

import (
	"archive/zip"
	"bytes"
	"encoding/json"
	"io"
	"mime/multipart"
	"net/http"
	"net/http/httptest"
	"net/textproto"
	"strings"
	"testing"
	"testing/fstest"
	"time"

	"github.com/JesseWebDotCom/paddy/internal/bambu"
	"github.com/JesseWebDotCom/paddy/internal/events"
	"github.com/JesseWebDotCom/paddy/internal/ftps"
	"github.com/JesseWebDotCom/paddy/internal/library"
	"github.com/JesseWebDotCom/paddy/internal/queue"
	"github.com/JesseWebDotCom/paddy/internal/settings"
	"github.com/JesseWebDotCom/paddy/internal/timelapse"
)

func sliced3mf() []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("Metadata/slice_info.config")
	w.Write([]byte(`<config><plate><metadata key="index" value="1"/><metadata key="prediction" value="3600"/>
<object identify_id="206" name="Cube"/><object identify_id="207" name="Ball"/>
<filament id="1" type="PLA" color="#ff0000" used_g="10" used_m="3"/></plate></config>`))
	w, _ = zw.Create("Metadata/plate_1.gcode")
	w.Write([]byte("G1"))
	zw.Close()
	return b.Bytes()
}

type fakeFiles struct {
	stored map[string][]byte
	have   []ftps.Entry
	tl     map[string][]byte // the SD card's timelapse folder; nil means there is no folder
	gone   []string
}

func (f *fakeFiles) List(dir string) ([]ftps.Entry, error) {
	if dir == "timelapse" {
		if f.tl == nil {
			return nil, &textproto.Error{Code: 550, Msg: "no such directory"}
		}
		var out []ftps.Entry
		for n, b := range f.tl {
			out = append(out, ftps.Entry{Name: n, Size: int64(len(b))})
		}
		return out, nil
	}
	return f.have, nil
}
func (f *fakeFiles) Retrieve(name string, w io.Writer, max int64) error {
	b, ok := f.tl[strings.TrimPrefix(name, "timelapse/")]
	if !ok {
		return &textproto.Error{Code: 550, Msg: "no such file"}
	}
	_, err := w.Write(b)
	return err
}
func (f *fakeFiles) Delete(name string) error { f.gone = append(f.gone, name); return nil }
func (f *fakeFiles) Store(name string, r io.Reader) error {
	b, _ := io.ReadAll(r)
	f.stored[name] = b
	return nil
}
func (f *fakeFiles) Close() {}

type env struct {
	s  *Server
	st *bambu.Store
	p  *rec
	ff *fakeFiles
	h  http.Handler
}

func newEnv(t *testing.T) *env {
	st := bambu.NewStore("P1S")
	st.SetOnline(true)
	st.Apply([]byte(`{"print":{"gcode_state":"IDLE","ams":{"tray_now":"0","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":90}]}]}}}`))
	p := &rec{}
	s := New(st, p, nil, fstest.MapFS{"index.html": {Data: []byte("hi")}, "send.html": {Data: []byte("send page")}})
	lib, _ := library.Open(t.TempDir())
	q, _ := queue.Open(t.TempDir())
	set, _ := settings.Open(t.TempDir())
	tl, _ := timelapse.Open(t.TempDir())
	ff := &fakeFiles{stored: map[string][]byte{}}
	s.EnablePrintJobs(lib, q, set, tl, func() (PrinterFiles, error) { return ff, nil })
	return &env{s, st, p, ff, s.Handler()}
}

func (e *env) post(path, body string) (int, string) {
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("POST", path, strings.NewReader(body)))
	return w.Code, w.Body.String()
}

func (e *env) upload(t *testing.T, name string, data []byte) (int, string) {
	var b bytes.Buffer
	mw := multipart.NewWriter(&b)
	fw, _ := mw.CreateFormFile("file", name)
	fw.Write(data)
	mw.Close()
	r := httptest.NewRequest("POST", "/api/library/upload", &b)
	r.Header.Set("Content-Type", mw.FormDataContentType())
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, r)
	return w.Code, w.Body.String()
}

func TestUploadThenStartSendsTheFileAndTheCommand(t *testing.T) {
	e := newEnv(t)
	if code, body := e.upload(t, "Benchy.gcode.3mf", []byte("not a 3mf")); code != 400 {
		t.Fatalf("bad upload accepted: %d %s", code, body)
	}
	data := sliced3mf()
	if code, body := e.upload(t, "Benchy.gcode.3mf", data); code != 200 || !strings.Contains(body, `"seconds":3600`) {
		t.Fatalf("upload: %d %s", code, body)
	}
	start := `{"source":"library","name":"Benchy.gcode.3mf","plate":1,"useAms":true,"ams":[0],"options":{"bedLeveling":true}}`
	if code, body := e.post("/api/print/start", start); code != 204 {
		t.Fatalf("start: %d %s", code, body)
	}
	if !bytes.Equal(e.ff.stored["Benchy.gcode.3mf"], data) {
		t.Fatal("the file did not reach the printer")
	}
	if len(e.p.got) != 1 || !strings.Contains(string(e.p.got[0]), `"command":"project_file"`) || !strings.Contains(string(e.p.got[0]), "ftp:///Benchy.gcode.3mf") {
		t.Fatalf("command: %s", e.p.got)
	}
	// a file the printer already has is not sent again
	e.ff.have = []ftps.Entry{{Name: "Benchy.gcode.3mf", Size: int64(len(data))}}
	e.ff.stored = map[string][]byte{}
	e.post("/api/print/start", start)
	if len(e.ff.stored) != 0 {
		t.Fatal("uploaded a file the printer already had")
	}
}

func TestStartIsRefusedWhenUnsafe(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	if code, _ := e.post("/api/print/start", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`); code != 409 {
		t.Fatalf("started during a print: %d", code)
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE"}}`))
	if code, _ := e.post("/api/print/start", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[3]}`); code != 409 {
		t.Fatalf("started with an empty slot: %d", code)
	}
	// a type mismatch warns, and needs force
	e.st.Apply([]byte(`{"print":{"ams":{"tray_now":"0","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PETG","tray_color":"FF0000FF","remain":90}]}]}}}`))
	if code, body := e.post("/api/print/start", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`); code != 409 || !strings.Contains(body, "PETG") {
		t.Fatalf("mismatch should warn: %d %s", code, body)
	}
	if code, _ := e.post("/api/print/start", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0],"force":true}`); code != 204 {
		t.Fatalf("force: %d", code)
	}
	if code, _ := e.post("/api/print/start", `{"source":"library","name":"missing.3mf"}`); code != 400 {
		t.Fatalf("missing file: %d", code)
	}
	if len(e.p.got) != 1 {
		t.Fatalf("sent %d commands, want only the forced one", len(e.p.got))
	}
}

func TestQueueScheduleNeedsPlateClearAndRunsOnlyWhenIdle(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	add := `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`
	_, body := e.post("/api/queue/add", add)
	var it queue.Item
	json.Unmarshal([]byte(body), &it)
	soon := time.Now().Add(2 * time.Second).Unix()
	if code, _ := e.post("/api/queue/schedule", `{"id":"`+it.ID+`","startAt":`+itoa(soon)+`,"plateClear":false}`); code != 400 {
		t.Fatalf("scheduled without confirming the plate: %d", code)
	}
	if code, _ := e.post("/api/queue/schedule", `{"id":"`+it.ID+`","startAt":`+itoa(soon)+`,"plateClear":true}`); code != 200 {
		t.Fatalf("schedule: %d", code)
	}
	e.s.schedulerTick(time.Now()) // not time yet
	if len(e.p.got) != 0 {
		t.Fatal("started early")
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	e.s.schedulerTick(time.Now().Add(time.Minute)) // time, but the printer is busy
	if len(e.p.got) != 0 {
		t.Fatal("started on a busy printer")
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE"}}`))
	e.s.schedulerTick(time.Now().Add(time.Minute))
	if len(e.p.got) != 1 || len(e.s.jobs.Queue.List()) != 0 {
		t.Fatalf("did not start when due: sent %d, queue %d", len(e.p.got), len(e.s.jobs.Queue.List()))
	}
}

func TestFinishByWorksBackFromTheEstimate(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	_, body := e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
	var it queue.Item
	json.Unmarshal([]byte(body), &it)
	finish := time.Now().Add(5 * time.Hour).Unix()
	code, out := e.post("/api/queue/schedule", `{"id":"`+it.ID+`","finishBy":`+itoa(finish)+`,"plateClear":true}`)
	var got struct{ StartAt int64 }
	json.Unmarshal([]byte(out), &got)
	if code != 200 || got.StartAt != finish-3600 {
		t.Fatalf("start should be an hour (the estimate) before the finish time: %d %s", code, out)
	}
}

func itoa(n int64) string { b, _ := json.Marshal(n); return string(b) }

func TestSkipObjects(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "Cube.gcode.3mf", sliced3mf())
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"Cube","gcode_file":"Metadata/plate_1.gcode"}}`))
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/print/objects", nil))
	if !strings.Contains(w.Body.String(), `"found":true`) || !strings.Contains(w.Body.String(), "Ball") {
		t.Fatalf("objects: %s", w.Body)
	}
	if code, body := e.post("/api/print/skip", `{"ids":[999]}`); code != 400 {
		t.Fatalf("skipped an object that is not there: %d %s", code, body)
	}
	if code, _ := e.post("/api/print/skip", `{"ids":[206,207]}`); code != 400 {
		t.Fatalf("skipped everything: %d", code)
	}
	if code, _ := e.post("/api/print/skip", `{"ids":[207]}`); code != 204 {
		t.Fatalf("skip: %d", code)
	}
	if len(e.p.got) != 1 || !strings.Contains(string(e.p.got[0]), `"obj_list":[207]`) {
		t.Fatalf("command: %s", e.p.got)
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"IDLE"}}`))
	if code, _ := e.post("/api/print/skip", `{"ids":[207]}`); code != 400 {
		t.Fatalf("skipped with no print running: %d", code)
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"Someone elses print"}}`))
	if code, body := e.post("/api/print/skip", `{"ids":[207]}`); code != 400 || !strings.Contains(body, "library") {
		t.Fatalf("print not in the library: %d %s", code, body)
	}
}

func TestTimelapseRecordsLayersAndHoldsTheCameraOnce(t *testing.T) {
	e := newEnv(t)
	jpg := []byte{0xff, 0xd8, 0xff, 1, 2}
	e.s.Camera = func(stop <-chan struct{}, f func([]byte)) error {
		f(jpg)
		<-stop
		return nil
	}
	e.s.jobs.Settings.Set(settings.Values{Timelapse: true, Watts: 100, Currency: "$"})
	e.s.PrintEvent(events.Event{Type: events.Started, Job: "Cube"}, bambu.State{})
	time.Sleep(50 * time.Millisecond)
	if e.s.viewers != 1 {
		t.Fatalf("camera users: %d", e.s.viewers)
	}
	e.s.PrintTick(bambu.State{Layer: 1})
	e.s.jobs.lastFrameAt = time.Time{} // skip the 4 second wait in the test
	e.s.PrintTick(bambu.State{Layer: 1})
	e.s.jobs.lastFrameAt = time.Time{}
	e.s.PrintTick(bambu.State{Layer: 2})
	e.s.PrintEvent(events.Event{Type: events.Done, Job: "Cube"}, bambu.State{})
	if e.s.viewers != 0 {
		t.Fatalf("camera still held: %d", e.s.viewers)
	}
	l := e.s.jobs.Timelapse.List()
	if len(l) != 1 || l[0].Frames != 2 || l[0].Name != "Cube" {
		t.Fatalf("recording: %+v", l)
	}
}

func TestQueuePromptAfterAPrintEnds(t *testing.T) {
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
	e.s.PrintEvent(events.Event{Type: events.Done}, bambu.State{})
	w := httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/queue", nil))
	if !strings.Contains(w.Body.String(), `"awaitingClear":true`) {
		t.Fatalf("not asking to clear the plate: %s", w.Body)
	}
	e.post("/api/queue/dismiss", `{}`)
	w = httptest.NewRecorder()
	e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/queue", nil))
	if !strings.Contains(w.Body.String(), `"awaitingClear":false`) {
		t.Fatalf("still asking: %s", w.Body)
	}
}

// The "Is the plate clear?" question is only asked while the printer is online and free. In any other state the
// server says it is not waiting, so no screen shows a button that can only fail.
func TestPlateQuestionOnlyWhenThePrinterIsFree(t *testing.T) {
	cases := []struct {
		gcode  string
		online bool
		want   bool
	}{
		{"IDLE", true, true}, {"FINISH", true, true}, {"FAILED", true, true},
		{"PREPARE", true, false}, {"SLICING", true, false}, {"RUNNING", true, false}, {"PAUSE", true, false},
		{"FINISH", false, false}, {"IDLE", false, false},
	}
	for _, c := range cases {
		e := newEnv(t)
		e.upload(t, "a.gcode.3mf", sliced3mf())
		e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
		e.s.PrintEvent(events.Event{Type: events.Done}, bambu.State{})
		e.st.Apply([]byte(`{"print":{"gcode_state":"` + c.gcode + `"}}`))
		e.st.SetOnline(c.online)
		w := httptest.NewRecorder()
		e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/queue", nil))
		got := strings.Contains(w.Body.String(), `"awaitingClear":true`)
		if got != c.want {
			t.Errorf("%s online=%v: awaitingClear=%v, want %v (%s)", c.gcode, c.online, got, c.want, w.Body)
		}
		free := strings.Contains(w.Body.String(), `"printerFree":true`)
		if free != (c.want) {
			t.Errorf("%s online=%v: printerFree=%v", c.gcode, c.online, free)
		}
	}
	// A race: the question was shown, then a print began. The start is refused with a plain sentence and the
	// item stays in the queue.
	e := newEnv(t)
	e.upload(t, "a.gcode.3mf", sliced3mf())
	e.post("/api/queue/add", `{"source":"library","name":"a.gcode.3mf","useAms":true,"ams":[0]}`)
	e.s.PrintEvent(events.Event{Type: events.Done}, bambu.State{})
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING"}}`))
	id := e.s.jobs.Queue.List()[0].ID
	code, msg := e.post("/api/queue/start", `{"id":"`+id+`"}`)
	if code < 400 || !strings.Contains(msg, "busy") {
		t.Fatalf("a busy start was not refused plainly: %d %s", code, msg)
	}
	if len(e.s.jobs.Queue.List()) != 1 || sawProjectFile(e) {
		t.Fatal("the busy start changed the queue or reached the printer")
	}
}

// What the screens say about the running print: from the library file when there is one, otherwise only the name and the spools.
func TestPrintInfoFromTheLibraryAndWithoutAFile(t *testing.T) {
	e := newEnv(t)
	get := func() (out struct {
		Job, Source, Title, Designer, Description string
		Grams                                     float64
		Filaments                                 []struct{ Type, Name string }
	}) {
		w := httptest.NewRecorder()
		e.h.ServeHTTP(w, httptest.NewRequest("GET", "/api/print/info", nil))
		if err := json.Unmarshal(w.Body.Bytes(), &out); err != nil {
			t.Fatal(err, w.Body.String())
		}
		return
	}
	e.st.Apply([]byte(`{"print":{"gcode_state":"RUNNING","subtask_name":"Ghost","ams":{"tray_now":"0","ams":[{"id":"0","tray":[{"id":"0","tray_type":"PLA","tray_color":"FF0000FF","remain":90}]}]}}}`))
	o := get() // no such file anywhere: the name and the spool in use, nothing invented
	if o.Job != "Ghost" || o.Source != "none" || o.Title != "" || o.Description != "" || len(o.Filaments) != 1 || o.Filaments[0].Name != "Red" {
		t.Fatalf("no file: %+v", o)
	}
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	w, _ := zw.Create("Metadata/slice_info.config")
	w.Write([]byte(`<config><plate><metadata key="index" value="1"/><metadata key="weight" value="12.5"/><filament id="1" type="PLA" color="#2266ff" used_g="12.5" used_m="3"/></plate></config>`))
	w, _ = zw.Create("3D/3dmodel.model")
	w.Write([]byte(`<model><metadata name="Title">Desk organizer</metadata><metadata name="Designer">Sam Maker</metadata><metadata name="Description">Trays for pens.</metadata><resources/></model>`))
	zw.Close()
	if code, body := e.upload(t, "Desk.gcode.3mf", b.Bytes()); code != 200 {
		t.Fatalf("upload: %d %s", code, body)
	}
	e.st.Apply([]byte(`{"print":{"subtask_name":"Desk"}}`))
	o = get()
	if o.Source != "library" || o.Title != "Desk organizer" || o.Designer != "Sam Maker" || o.Description != "Trays for pens." || o.Grams != 12.5 || len(o.Filaments) != 1 || o.Filaments[0].Name != "Blue" {
		t.Fatalf("library: %+v", o)
	}
}
