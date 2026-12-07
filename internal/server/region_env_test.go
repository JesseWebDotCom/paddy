package server

import "github.com/JesseWebDotCom/paddy/internal/region"

// The tests must not depend on the machine they run on: with no zone set, the region is unknown and the units are metric.
func init() { region.System = func() region.Env { return region.Env{} } }
