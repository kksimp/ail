package main

import (
	"fmt"
	"os"
	"strconv"
)

func main() {
	n := 3000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	total := 0
	a, b := "", ""
	for i := 0; i < n; i++ {
		x := i*7919%1000003 - 500000
		a = strconv.Itoa(x)
		b = strconv.FormatFloat(float64(x)/7.0, 'f', 3, 64)
		total += len(a) + len(b)
	}
	fmt.Printf("total %d, last %s %s\n", total, a, b)
}
