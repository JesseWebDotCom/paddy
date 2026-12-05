.PHONY: build test demo dist icons release
build:
	CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o paddy .
test:
	go vet ./... && go test ./...
demo: build
	./paddy --demo
icons:
	go run ./tools/mkicons
# Static binaries for a Pi, an LXC container, a NAS or a Mac.
dist:
	mkdir -p dist
	GOOS=linux GOARCH=arm64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-linux-arm64 .
	GOOS=linux GOARCH=arm GOARM=7 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-linux-armv7 .
	GOOS=linux GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-linux-amd64 .
	GOOS=darwin GOARCH=arm64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o dist/paddy-darwin-arm64 .

release:
	scripts/release.sh $(V)
