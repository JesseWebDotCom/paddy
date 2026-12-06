package threemf

import (
	"archive/zip"
	"bytes"
	"image"
	"image/color"
	"image/png"
	"testing"
)

func makeFile(t *testing.T, parts map[string][]byte) []byte {
	var buf bytes.Buffer
	zw := zip.NewWriter(&buf)
	for name, b := range parts {
		w, _ := zw.Create(name)
		w.Write(b)
	}
	zw.Close()
	return buf.Bytes()
}

func pngBytes(w, h int) []byte {
	img := image.NewRGBA(image.Rect(0, 0, w, h))
	img.Set(1, 1, color.White)
	var b bytes.Buffer
	png.Encode(&b, img)
	return b.Bytes()
}

const slice = `<?xml version="1.0" encoding="UTF-8"?>
<config>
  <header><header_item key="X-BBL-Client-Type" value="slicer"/></header>
  <plate>
    <metadata key="index" value="1"/>
    <metadata key="prediction" value="3725"/>
    <metadata key="weight" value="12.5"/>
    <object identify_id="206" name="Cube" skipped="false"/>
    <object identify_id="207" name="Sphere" skipped="true"/>
    <filament id="1" tray_info_idx="GFA00" type="PLA" color="#FFAA00" used_m="4.2" used_g="12.5"/>
  </plate>
  <plate>
    <metadata key="index" value="2"/>
    <metadata key="prediction" value="600"/>
    <filament id="1" type="PETG" color="#00FF00" used_m="1" used_g="3"/>
    <filament id="2" type="PETG" color="#0000FF" used_m="1" used_g="2"/>
  </plate>
</config>`

func TestReadsPlatesObjectsAndFilament(t *testing.T) {
	data := makeFile(t, map[string][]byte{
		"Metadata/slice_info.config": []byte(slice),
		"Metadata/plate_1.png":       pngBytes(512, 384),
		"Metadata/plate_1.gcode":     []byte("G1"),
		"Metadata/plate_1.json":      []byte(`{"bbox_objects":[{"id":206,"name":"Cube","bbox":[10,20,110,120]},{"id":999,"name":"x","bbox":[1,2,3,4]}]}`),
	})
	info, err := Read(data)
	if err != nil {
		t.Fatal(err)
	}
	if len(info.Plates) != 2 {
		t.Fatalf("plates: %d", len(info.Plates))
	}
	p := info.Plates[0]
	if p.Index != 1 || p.Seconds != 3725 || p.Grams != 12.5 || !p.HasThumb || !p.HasGcode || p.ImageW != 512 || p.ImageH != 384 {
		t.Fatalf("plate 1: %+v", p)
	}
	if len(p.Filaments) != 1 || p.Filaments[0].Type != "PLA" || p.Filaments[0].Color != "#ffaa00" || p.Filaments[0].UsedG != 12.5 {
		t.Fatalf("filaments: %+v", p.Filaments)
	}
	if len(p.Objects) != 2 || p.Objects[0].ID != 206 || len(p.Objects[0].BBox) != 4 || !p.Objects[1].Skipped || len(p.Objects[1].BBox) != 0 {
		t.Fatalf("objects: %+v", p.Objects)
	}
	p2 := info.Plates[1]
	if p2.Grams != 5 || len(p2.Filaments) != 2 || p2.HasThumb {
		t.Fatalf("plate 2 (weight from filaments): %+v", p2)
	}
	if _, ok := info.Plate(2); !ok {
		t.Fatal("Plate(2)")
	}
	if b, err := Thumbnail(data, 1); err != nil || len(b) < 8 || string(b[1:4]) != "PNG" {
		t.Fatalf("thumbnail: %v", err)
	}
	if _, err := Thumbnail(data, 2); err == nil {
		t.Fatal("thumbnail for a plate without one")
	}
}

func TestRefusesFilesItCannotUse(t *testing.T) {
	if _, err := Read([]byte("not a zip")); err == nil {
		t.Fatal("accepted garbage")
	}
	if _, err := Read(makeFile(t, map[string][]byte{"3D/3dmodel.model": []byte("x")})); err != ErrNotSliced {
		t.Fatalf("unsliced file: %v", err)
	}
	if _, err := Read(makeFile(t, map[string][]byte{"Metadata/slice_info.config": []byte("<config></config>")})); err != ErrNotSliced {
		t.Fatalf("empty config: %v", err)
	}
	big := bytes.Repeat([]byte("a"), maxPart+10)
	if _, err := Read(makeFile(t, map[string][]byte{"Metadata/slice_info.config": big})); err == nil {
		t.Fatal("read an oversized part")
	}
}

func TestReadsThePrinterTheFileWasSlicedFor(t *testing.T) {
	sliceP := `<config><plate><metadata key="index" value="1"/><metadata key="printer_model_id" value="N1"/>` +
		`<metadata key="nozzle_diameters" value="0.6"/><metadata key="support_used" value="true"/>` +
		`<filament id="1" type="PLA" color="#FFFFFF" used_g="5"/></plate></config>`
	settings := `{"printer_model":"Bambu Lab A1 mini","nozzle_diameter":["0.6"],"printable_area":["0x0","180x0","180x180","0x180"],` +
		`"curr_bed_type":"Textured PEI Plate","enable_support":"0","brim_type":"auto_brim"}`
	info, err := Read(makeFile(t, map[string][]byte{"Metadata/slice_info.config": []byte(sliceP), "Metadata/project_settings.config": []byte(settings)}))
	if err != nil {
		t.Fatal(err)
	}
	p := info.Project
	if p.NozzleMM != 0.6 || p.BedMM != 180 || p.BedType != "Textured PEI Plate" || !p.Support || !p.Brim || (p.PrinterModel != "N1" && p.PrinterModel != "Bambu Lab A1 mini") {
		t.Fatalf("%+v", p)
	}
}

func TestAFileThatSaysNothingAboutThePrinterIsFine(t *testing.T) {
	info, err := Read(makeFile(t, map[string][]byte{"Metadata/slice_info.config": []byte(slice), "Metadata/project_settings.config": []byte("not json {")}))
	if err != nil {
		t.Fatal(err)
	}
	if info.Project != (Project{}) {
		t.Fatalf("%+v", info.Project)
	}
}

func TestReadsWhoMadeTheModel(t *testing.T) {
	model := `<?xml version="1.0" encoding="UTF-8"?>
<model unit="millimeter" xml:lang="en-US">
 <metadata name="Title">Desk organizer</metadata>
 <metadata name="Designer">Sam Maker</metadata>
 <metadata name="Description">Three trays for pens and small things.</metadata>
 <metadata name="License">CC-BY</metadata>
 <resources><object id="1"><mesh/></object></resources>
 <metadata name="Title">late metadata must be ignored</metadata>
</model>`
	data := makeFile(t, map[string][]byte{"Metadata/slice_info.config": []byte(slice), "3D/3dmodel.model": []byte(model)})
	info, err := Read(data)
	if err != nil {
		t.Fatal(err)
	}
	m := info.Model
	if m.Title != "Desk organizer" || m.Designer != "Sam Maker" || m.License != "CC-BY" || m.Description != "Three trays for pens and small things." {
		t.Fatalf("model: %+v", m)
	}
	plain := makeFile(t, map[string][]byte{"Metadata/slice_info.config": []byte(slice)}) // a file with no model details is fine
	if info, err = Read(plain); err != nil || info.Model != (Model{}) {
		t.Fatalf("plain: %v %+v", err, info)
	}
}
