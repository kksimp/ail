package main

import (
	"fmt"
	"os"
	"slices"
	"strconv"
)

func main() {
	n := 3000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	seed := 21
	xs := make([]float64, 0)
	for i := 0; i < n; i++ {
		seed = (seed*1103515245 + 12345) % 2147483648
		xs = append(xs, float64(seed%2000000-1000000)/7.0)
	}
	sorted := slices.Clone(xs)
	slices.Sort(sorted)
	chk := 0
	for i := 0; i < n; i += 1000 {
		chk = (chk*31 + int(sorted[i]*1000.0)) % 1000000007
	}
	fmt.Printf("floats %d, first %.4f, last %.4f, check %d\n", n, sorted[0], sorted[n-1], chk)
}
