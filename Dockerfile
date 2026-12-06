# Builds Paddy for any platform Docker can target (linux/amd64, linux/arm64, linux/arm/v7):
#   docker buildx build --platform linux/amd64,linux/arm64 -t paddy .
FROM --platform=$BUILDPLATFORM golang:1.26-alpine AS build
ARG TARGETOS
ARG TARGETARCH
ARG TARGETVARIANT
ARG VERSION=docker
WORKDIR /src
COPY go.mod ./
COPY . .
RUN GOOS=$TARGETOS GOARCH=$TARGETARCH GOARM=${TARGETVARIANT#v} CGO_ENABLED=0 \
    go build -trimpath -ldflags "-s -w -X github.com/JesseWebDotCom/paddy/internal/version.Version=$VERSION" -o /paddy .

# An empty data folder owned by the user the program runs as. A named volume copies this owner the first time it is used.
# (A folder on the host that you mount instead must be writable by user 65532: chown 65532:65532 <folder>.)
RUN mkdir /data

FROM scratch
COPY --from=build /paddy /paddy
COPY --from=build --chown=65532:65532 /data /data
# Not root: the program needs no privileges, so a flaw in it cannot touch the rest of the container.
USER 65532:65532
ENV PADDY_DATA=/data
VOLUME /data
EXPOSE 8080
ENTRYPOINT ["/paddy"]
