package main

import (
	"fmt"
	"os"
	"strings"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	text := string(b)
	lines := strings.Split(text, "\n")
	words, joined := 0, 0
	for _, line := range lines {
		ws := strings.Split(line, " ")
		words += len(ws)
		joined += len(strings.Join(ws, ","))
	}
	again := strings.Join(lines, "\n")
	fmt.Printf("lines %d, words %d, joined %d, same %v\n", len(lines), words, joined, len(again) == len(text))
}
