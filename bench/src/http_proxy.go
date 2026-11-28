package main

import (
	"io"
	"net/http"
)

func main() {
	client := &http.Client{Transport: &http.Transport{MaxIdleConnsPerHost: 10000}}
	http.ListenAndServe(":8080", http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		resp, err := client.Get("http://127.0.0.1:9000" + r.URL.RequestURI())
		if err != nil {
			http.Error(w, err.Error(), http.StatusBadGateway)
			return
		}
		defer resp.Body.Close()
		io.Copy(w, resp.Body)
	}))
}
