package ftps

import "testing"

func TestOddListingsAndReplies(t *testing.T) {
	for _, l := range []string{"", " ", "d", "total 0", "-rw-r--r-- 1 a b c d e f", "drwxr-xr-x 2 u g NaN Jan 1 00:00 ..", "-rw 1 2 3 99999999999999999999 a b c name with spaces"} {
		parseLine(l)
	}
	for _, m := range []string{"", "(", ")", "()", "(1,2,3,4,5)", "(1,2,3,4,x,y)", "(1,2,3,4,-1,99999999999)", "227 Entering (a,b,c,d,e,f)", ")("} {
		parsePasv(m)
	}
}

func FuzzParseLine(f *testing.F) {
	f.Add("-rw-r--r-- 1 root root 1234 Dec  5 12:00 Benchy.gcode.3mf")
	f.Add("drwxr-xr-x 2 root root 4096 Dec  5 12:00 cache")
	f.Fuzz(func(t *testing.T, s string) { parseLine(s) })
}

func FuzzParsePasv(f *testing.F) {
	f.Add("227 Entering Passive Mode (192,0,2,1,200,10)")
	f.Fuzz(func(t *testing.T, s string) { parsePasv(s) })
}
