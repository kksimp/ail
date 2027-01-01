package main

import (
	"fmt"
	"os"
	"strconv"
	"strings"
)

func main() {
	n := 2000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	var parts []string
	for i := 0; i < n; i++ {
		parts = append(parts, "item "+strconv.Itoa(i)+": "+strconv.Itoa(i*3)+";")
	}
	s := strings.Join(parts, "")
	fmt.Printf("length %d, tail %s\n", len(s), s[len(s)-20:])
}
