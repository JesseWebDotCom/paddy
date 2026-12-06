// mkposebin writes the pose pictures exactly as GET /api/mascot/<state> sends them (see internal/server/mascot.go), one
// <state>.pose file each. The Tab5 simulator reads them in place of the server:
//
//	go run ./tools/mkposebin tab5/sim/poses
package main

import (
	"fmt"
	"os"
	"path/filepath"

	"github.com/JesseWebDotCom/paddy/internal/server"
)

func main() {
	dir := "poses"
	if len(os.Args) > 1 {
		dir = os.Args[1]
	}
	if err := os.MkdirAll(dir, 0o755); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	for _, st := range server.PoseStates() {
		b, ok := server.PoseBinary(st)
		if !ok {
			fmt.Fprintln(os.Stderr, "no picture for", st)
			os.Exit(1)
		}
		if err := os.WriteFile(filepath.Join(dir, st+".pose"), b, 0o644); err != nil {
			fmt.Fprintln(os.Stderr, err)
			os.Exit(1)
		}
	}
	fmt.Println(len(server.PoseStates()), "poses written to", dir)
}
