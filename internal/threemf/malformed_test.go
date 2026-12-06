package threemf

import (
	"archive/zip"
	"bytes"
	"strconv"
	"testing"
)

func zipOf(parts map[string]string) []byte {
	var b bytes.Buffer
	zw := zip.NewWriter(&b)
	for n, c := range parts {
		w, _ := zw.Create(n)
		w.Write([]byte(c))
	}
	zw.Close()
	return b.Bytes()
}

// Files from other slicers, half-written files and hostile files must be refused or read without a panic.
func TestMalformedFilesNeverPanic(t *testing.T) {
	cfg := func(plate string) map[string]string {
		return map[string]string{"Metadata/slice_info.config": "<config>" + plate + "</config>"}
	}
	cases := map[string][]byte{
		"empty":            {},
		"one byte":         {0x50},
		"zip magic only":   []byte("PK\x03\x04"),
		"truncated zip":    zipOf(cfg(`<plate/>`))[:20],
		"no plates":        zipOf(cfg(``)),
		"plate no meta":    zipOf(cfg(`<plate/>`)),
		"bad xml":          zipOf(map[string]string{"Metadata/slice_info.config": "<config><plate>"}),
		"not xml":          zipOf(map[string]string{"Metadata/slice_info.config": "\x00\x01\x02"}),
		"huge numbers":     zipOf(cfg(`<plate><metadata key="prediction" value="1e999"/><metadata key="weight" value="-1e999"/><metadata key="index" value="99999999999999999999"/></plate>`)),
		"negative index":   zipOf(cfg(`<plate><metadata key="index" value="-3"/></plate>`)),
		"nan weight":       zipOf(cfg(`<plate><metadata key="weight" value="NaN"/></plate>`)),
		"filament no attr": zipOf(cfg(`<plate><filament/></plate>`)),
		"object no id":     zipOf(cfg(`<plate><object/></plate>`)),
		"bad png":          zipOf(map[string]string{"Metadata/slice_info.config": "<config><plate><metadata key=\"index\" value=\"1\"/></plate></config>", "Metadata/plate_1.png": "not a png"}),
		"bad boxes json": zipOf(map[string]string{"Metadata/slice_info.config": "<config><plate><metadata key=\"index\" value=\"1\"/><object identify_id=\"1\"/></plate></config>",
			"Metadata/plate_1.json": `{"bbox_objects":[{"id":1,"bbox":[1,2,3]},{"id":1,"bbox":"x"},null,5]}`}),
		"deep xml": zipOf(cfg(func() string {
			s := ""
			for i := 0; i < 3000; i++ {
				s += "<plate>"
			}
			return s
		}())),
	}
	for name, data := range cases {
		func() {
			defer func() {
				if r := recover(); r != nil {
					t.Errorf("%s: panic: %v", name, r)
				}
			}()
			info, err := Read(data)
			if err == nil && info == nil {
				t.Errorf("%s: no error and no info", name)
			}
			if info != nil {
				for _, p := range info.Plates {
					info.Plate(p.Index)
					Thumbnail(data, p.Index)
				}
			}
		}()
	}
}

func FuzzRead(f *testing.F) {
	f.Add(zipOf(map[string]string{"Metadata/slice_info.config": `<config><plate><metadata key="index" value="1"/><metadata key="prediction" value="60"/><object identify_id="1" name="x"/><filament id="1" type="PLA" color="#fff" used_g="1"/></plate></config>`, "Metadata/plate_1.json": `{"bbox_objects":[{"id":1,"bbox":[1,2,3,4]}]}`}))
	f.Add([]byte("PK"))
	f.Add([]byte{})
	f.Fuzz(func(t *testing.T, data []byte) {
		info, err := Read(data)
		if info != nil && err == nil {
			for _, p := range info.Plates {
				Thumbnail(data, p.Index)
			}
		}
	})
}

// A file with thousands of plates would make the server decode thousands of pictures. A real project has a handful.
func TestTooManyPlatesAreRefused(t *testing.T) {
	plates := func(n int) []byte {
		s := ""
		for i := 1; i <= n; i++ {
			s += `<plate><metadata key="index" value="` + itoa(i) + `"/></plate>`
		}
		return zipOf(map[string]string{"Metadata/slice_info.config": "<config>" + s + "</config>"})
	}
	if _, err := Read(plates(64)); err != nil {
		t.Fatalf("64 plates: %v", err)
	}
	if _, err := Read(plates(65)); err == nil {
		t.Fatal("65 plates were accepted")
	}
}

func itoa(n int) string { return strconv.Itoa(n) }
