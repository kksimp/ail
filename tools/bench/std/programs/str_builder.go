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
	var b strings.Builder
	for i := 0; i < n; i++ {
		b.WriteString("item ")
		b.WriteString(strconv.Itoa(i))
		b.WriteString(": ")
		b.WriteString(strconv.Itoa(i * 3))
		b.WriteString(";")
	}
	s := b.String()
	fmt.Printf("length %d, tail %s\n", len(s), s[len(s)-20:])
}
