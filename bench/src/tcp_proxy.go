package main

import (
	"bufio"
	"fmt"
	"io"
	"net"
	"strconv"
	"strings"
)

func readHead(r *bufio.Reader) (string, int, error) {
	var head strings.Builder
	length := 0
	for {
		line, err := r.ReadString('\n')
		if err != nil {
			return "", 0, err
		}
		head.WriteString(line)
		if v, ok := strings.CutPrefix(line, "Content-Length: "); ok {
			length, _ = strconv.Atoi(strings.TrimSpace(v))
		}
		if line == "\r\n" {
			return head.String(), length, nil
		}
	}
}

func proxyConnection(client net.Conn) {
	upstream, err := net.Dial("tcp", "127.0.0.1:9000")
	if err != nil {
		return
	}
	defer upstream.Close()
	fromClient, fromUpstream := bufio.NewReader(client), bufio.NewReader(upstream)
	toClient := bufio.NewWriter(client) // small responses go out in one write, large ones stream
	for {
		// request line: "GET /path HTTP/1.1"
		req, _, err := readHead(fromClient)
		if err != nil {
			return
		}
		path := strings.Fields(req)[1]

		if _, err := fmt.Fprintf(upstream, "GET %s HTTP/1.1\r\nHost: upstream\r\n\r\n", path); err != nil {
			return
		}
		head, length, err := readHead(fromUpstream)
		if err != nil {
			return
		}
		// write the head, stream the body, then flush whatever is still buffered
		if _, err := toClient.WriteString(head); err != nil {
			return
		}
		if _, err := io.CopyN(toClient, fromUpstream, int64(length)); err != nil {
			return
		}
		if err := toClient.Flush(); err != nil {
			return
		}
	}
}

func main() {
	ln, err := net.Listen("tcp", ":8080")
	if err != nil {
		panic(err)
	}
	for {
		c, err := ln.Accept()
		if err != nil {
			continue
		}
		go func() {
			proxyConnection(c)
			defer c.Close()
		}()
	}
}
