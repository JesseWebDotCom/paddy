package bambu

import "testing"

func TestEndedAt(t *testing.T) {
	st := NewStore("X1C")
	st.mu.Lock()
	defer st.mu.Unlock()
	st.setPhase("done") // restart: result already there, end unknown
	if st.s.EndedAt != 0 {
		t.Fatal("unknown end must stay 0")
	}
	st.setPhase("printing")
	st.setPhase("done")
	if st.s.EndedAt == 0 {
		t.Fatal("a seen end is stamped")
	}
	at := st.s.EndedAt
	st.setPhase("offline")
	st.setPhase("done")
	if st.s.EndedAt != at {
		t.Fatal("a Wi-Fi blip must not move the end time")
	}
	st.setPhase("idle")
	if st.s.EndedAt != 0 {
		t.Fatal("cleared when the result goes away")
	}
}
