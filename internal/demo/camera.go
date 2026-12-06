package demo

import (
	"embed"
	"fmt"
	"time"
)

//go:embed frames/*.jpg
var frameFS embed.FS

// FrameCount is how many different pictures the demo camera has: the harbor boat at fourteen stages of its print, drawn by
// tools/mkdemoplates. Frame goes round them.
const FrameCount = 14

// Frame is picture number i of the demo camera (640 x 360 JPEG), counting from 0 and starting over after FrameCount: a print growing
// layer by layer under the toolhead.
func Frame(i int) []byte {
	if i < 0 {
		i = -i
	}
	b, err := frameFS.ReadFile(fmt.Sprintf("frames/f%02d.jpg", i%FrameCount))
	if err != nil {
		panic(err)
	}
	return b
}

// Camera plays the demo pictures round and round so the camera screen can be tried without a printer.
func Camera(stop <-chan struct{}, onFrame func([]byte)) error {
	t := time.NewTicker(200 * time.Millisecond)
	defer t.Stop()
	for i := 0; ; i++ {
		onFrame(Frame(i))
		select {
		case <-stop:
			return nil
		case <-t.C:
		}
	}
}
