// Package version holds the build version. Release builds set Version with
// -ldflags "-X github.com/JesseWebDotCom/paddy/internal/version.Version=1.2.3".
package version

import "runtime/debug"

var Version = ""

// String returns the version, or the short commit, or "dev".
func String() string {
	if Version != "" {
		return Version
	}
	if bi, ok := debug.ReadBuildInfo(); ok {
		for _, s := range bi.Settings {
			if s.Key == "vcs.revision" && len(s.Value) >= 7 {
				return "dev-" + s.Value[:7]
			}
		}
	}
	return "dev"
}
