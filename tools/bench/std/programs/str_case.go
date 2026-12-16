package main

import (
	"bufio"
	"fmt"
	"os"
	"strings"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	total, trimmed, starts := 0, 0, 0
	sc := bufio.NewScanner(strings.NewReader(string(b)))
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	for sc.Scan() {
		line := sc.Text()
		t := strings.TrimSpace(line)
		up := strings.ToUpper(t)
		lo := strings.ToLower(t)
		trimmed += len(line) - len(t)
		total += len(up) + len(lo)
		if strings.HasPrefix(up, "THE ") {
			starts++
		}
	}
	fmt.Printf("total %d, trimmed %d, starts %d\n", total, trimmed, starts)
}
