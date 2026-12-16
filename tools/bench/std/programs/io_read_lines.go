package main

import (
	"bufio"
	"fmt"
	"os"
)

func main() {
	f, err := os.Open(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	lines, chars, longest := 0, 0, 0
	sc := bufio.NewScanner(f)
	sc.Buffer(make([]byte, 1<<20), 1<<20)
	for sc.Scan() {
		k := len(sc.Text())
		lines++
		chars += k
		if k > longest {
			longest = k
		}
	}
	fmt.Printf("lines %d, chars %d, longest %d\n", lines, chars, longest)
}
