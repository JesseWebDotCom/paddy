//go:build windows

package server

func (s *Server) diskFreePercent() float64 { return -1 }
