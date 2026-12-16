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
	n := strings.Count(text, "the")
	swapped := strings.ReplaceAll(text, "the", "THE")
	m := strings.Count(swapped, "THE")
	fmt.Printf("the %d, THE %d, length %d, first %d, last %d\n", n, m, len(swapped),
		strings.Index(text, "Mallory"), strings.LastIndex(text, "weather"))
}
