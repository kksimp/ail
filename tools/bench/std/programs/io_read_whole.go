package main

import (
	"fmt"
	"os"
)

func main() {
	data, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	lines := 0
	for _, b := range data {
		if b == '\n' {
			lines++
		}
	}
	fmt.Printf("bytes %d, lines %d\n", len(data), lines)
}
