package main

import (
	"flag"
	"fmt"
	"log"
	"net"
	"net/url"
	"os"
	"os/signal"
	"strings"
	"time"

	"github.com/gorilla/websocket"
)

func main() {
	relay := flag.String("url", "", "MIRRORX relay base URL, e.g. https://mirrorx-relay.onrender.com")
	code := flag.String("code", "", "8-digit temporary connection code")
	local := flag.String("local", "127.0.0.1:47990", "local MIRRORX server address")
	flag.Parse()

	if *relay == "" || len(*code) != 8 {
		log.Fatal("Usage: mirrorx-relay-agent --url=https://relay.example --code=12345678")
	}
	for _, c := range *code {
		if c < '0' || c > '9' {
			log.Fatal("Connection code must contain exactly 8 digits")
		}
	}

	u, err := url.Parse(*relay)
	if err != nil {
		log.Fatal(err)
	}
	switch strings.ToLower(u.Scheme) {
	case "https":
		u.Scheme = "wss"
	case "http":
		u.Scheme = "ws"
	default:
		log.Fatal("Relay URL must start with https://")
	}
	u.Path = strings.TrimRight(u.Path, "/") + "/ws"
	q := u.Query()
	q.Set("role", "pc")
	q.Set("code", *code)
	u.RawQuery = q.Encode()

	log.Printf("Connecting to MIRRORX relay. Connection code: %s", *code)
	var conn *websocket.Conn
	for attempt := 1; attempt <= 5; attempt++ {
		conn, _, err = websocket.DefaultDialer.Dial(u.String(), nil)
		if err == nil {
			break
		}
		log.Printf("Relay connection attempt %d failed: %v", attempt, err)
		time.Sleep(time.Duration(attempt) * time.Second)
	}
	if err != nil {
		log.Fatalf("Could not connect to relay: %v", err)
	}
	defer conn.Close()
	conn.SetReadLimit(16 * 1024 * 1024)

	localConn, err := net.DialTimeout("tcp", *local, 5*time.Second)
	if err != nil {
		log.Fatalf("Could not connect to local MIRRORX server at %s: %v", *local, err)
	}
	defer localConn.Close()

	done := make(chan struct{}, 2)
	go func() {
		defer func() { done <- struct{}{} }()
		for {
			messageType, payload, readErr := conn.ReadMessage()
			if readErr != nil {
				return
			}
			if messageType != websocket.BinaryMessage {
				continue
			}
			if _, writeErr := localConn.Write(payload); writeErr != nil {
				return
			}
		}
	}()

	go func() {
		defer func() { done <- struct{}{} }()
		buffer := make([]byte, 64*1024)
		for {
			n, readErr := localConn.Read(buffer)
			if n > 0 {
				if writeErr := conn.WriteMessage(websocket.BinaryMessage, buffer[:n]); writeErr != nil {
					return
				}
			}
			if readErr != nil {
				return
			}
		}
	}()

	interrupt := make(chan os.Signal, 1)
	signal.Notify(interrupt, os.Interrupt)
	select {
	case <-done:
		log.Println("Remote peer disconnected.")
	case <-interrupt:
		log.Println("Stopping relay agent.")
	}
	_ = conn.WriteMessage(websocket.CloseMessage,
		websocket.FormatCloseMessage(websocket.CloseNormalClosure, "PC agent stopped"))
	_ = localConn.Close()
	_ = conn.Close()
	fmt.Println("MIRRORX remote tunnel closed.")
}
