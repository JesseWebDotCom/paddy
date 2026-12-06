package render

import "errors"

// ErrNothingToDraw means the file holds neither a mesh nor a toolpath.
var ErrNothingToDraw = errors.New("render: the file has nothing to draw")
