package main

import (
	"fmt"
	"os"
	"strconv"
	"strings"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	text := strings.TrimSuffix(string(b), "\n")
	isum, fsum, n := 0, 0.0, 0
	for _, line := range strings.Split(text, "\n") {
		sp := strings.IndexByte(line, ' ')
		a, _ := strconv.Atoi(line[:sp])
		f, _ := strconv.ParseFloat(line[sp+1:], 64)
		isum += a
		fsum += f
		n++
	}
	fmt.Printf("lines %d, int sum %d, float sum %.3f\n", n, isum, fsum)
}
