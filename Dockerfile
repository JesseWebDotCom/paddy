FROM golang:1.22-alpine AS build
WORKDIR /src
COPY . .
RUN CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o /paddy .

FROM scratch
COPY --from=build /paddy /paddy
ENV PADDY_DATA=/data
VOLUME /data
EXPOSE 8080
ENTRYPOINT ["/paddy"]
