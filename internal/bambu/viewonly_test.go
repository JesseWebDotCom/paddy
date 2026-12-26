package bambu

import "testing"

// A printer in cloud mode says it only takes signed commands: fun bit 29, or flag3 bit 16 when it sends no fun.
func TestSignedPrinter(t *testing.T) {
	st := NewStore("P1S")
	st.Apply([]byte(`{"print":{"fun":"20000000"}}`))
	st.Apply([]byte(`{"print":{"wifi_signal":"-40dBm"}}`)) // an incremental report keeps it
	if !st.Snapshot().Signed {
		t.Fatal("fun bit 29 means signed")
	}
	st.Apply([]byte(`{"print":{"fun":"0","flag3":65536}}`))
	if st.Snapshot().Signed {
		t.Fatal("fun wins over flag3")
	}
	old := NewStore("P1S")
	old.Apply([]byte(`{"print":{"flag3":65536}}`))
	if !old.Snapshot().Signed {
		t.Fatal("flag3 bit 16 without fun means signed")
	}
}

func TestReadRequestsAreNotWrites(t *testing.T) {
	if !IsRead(PushAll()) || !IsRead(GetVersion()) || IsRead(Light(true)) || IsRead([]byte("junk")) {
		t.Fatal("only pushall and get_version are reads")
	}
}
