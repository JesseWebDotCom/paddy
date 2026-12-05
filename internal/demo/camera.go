package demo

import (
	"bytes"
	"image"
	"image/color"
	"image/jpeg"
	"time"
)

// Frame makes picture number i of the moving test picture.
func Frame(i int) []byte {
	img := image.NewRGBA(image.Rect(0, 0, 640, 360))
	for y := 0; y < 360; y++ {
		for x := 0; x < 640; x++ {
			v := uint8(20 + y/12)
			if x > (i*12)%640 && x < (i*12)%640+60 && y > 150 {
				v = 200
			}
			img.Set(x, y, color.RGBA{v, v, v + 10, 255})
		}
	}
	var b bytes.Buffer
	jpeg.Encode(&b, img, &jpeg.Options{Quality: 60})
	return b.Bytes()
}

// Camera makes a simple moving test picture so the camera screen can be tried
// without a printer.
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
