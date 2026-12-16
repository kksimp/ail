package main

import (
	"fmt"
	"os"
	"strconv"
)

func main() {
	n := 4000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	keys := n/2 + 1
	m := map[int]int{}
	seed, found, hits, removed := 7, 0, 0, 0
	for i := 0; i < n; i++ {
		seed = (seed*1103515245 + 12345) % 2147483648
		k := (seed >> 4) % keys
		op := seed % 4
		if op < 2 {
			m[k] = i
		} else if op == 2 {
			if v, ok := m[k]; ok {
				found += v % 1000
				hits++
			}
		} else if _, ok := m[k]; ok {
			delete(m, k)
			removed++
		}
	}
	sum := 0
	for k, v := range m {
		sum += k*3 + v
	}
	fmt.Printf("size %d, hits %d, found %d, removed %d, sum %d\n", len(m), hits, found, removed, sum)
}
