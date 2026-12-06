# Builds Paddy for any platform Docker can target (linux/amd64, linux/arm64, linux/arm/v7):
#   docker buildx build --platform linux/amd64,linux/arm64 -t paddy .
FROM --platform=$BUILDPLATFORM golang:1.22-alpine AS build
ARG TARGETOS
ARG TARGETARCH
ARG TARGETVARIANT
ARG VERSION=docker
WORKDIR /src
COPY go.mod ./
COPY . .
RUN GOOS=$TARGETOS GOARCH=$TARGETARCH GOARM=${TARGETVARIANT#v} CGO_ENABLED=0 \
    go build -trimpath -ldflags "-s -w -X github.com/JesseWebDotCom/paddy/internal/version.Version=$VERSION" -o /paddy .

FROM scratch
COPY --from=build /paddy /paddy
ENV PADDY_DATA=/data
VOLUME /data
EXPOSE 8080
ENTRYPOINT ["/paddy"]
