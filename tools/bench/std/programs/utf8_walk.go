package main

import (
	"fmt"
	"os"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	text := string(b)
	chars, wide, spaces, sum := 0, 0, 0, 0
	for _, c := range text {
		chars++
		code := int(c)
		if code > 127 {
			wide++
		}
		if c == ' ' {
			spaces++
		}
		sum = (sum + code*(chars%7+1)) % 1000000007
	}
	fmt.Printf("bytes %d, chars %d, non-ascii %d, spaces %d, check %d\n", len(text), chars, wide, spaces, sum)
}
