//go:build !windows

package server

import "syscall"

// diskFreePercent is how much of the data folder's disk is free, in percent; negative when it cannot be read.
func (s *Server) diskFreePercent() float64 {
	if s.DataDir == "" {
		return -1
	}
	var fs syscall.Statfs_t
	if syscall.Statfs(s.DataDir, &fs) != nil || fs.Blocks == 0 {
		return -1
	}
	return float64(fs.Bavail) / float64(fs.Blocks) * 100
}
