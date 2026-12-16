package main

import (
	"fmt"
	"os"
	"strconv"
)

func main() {
	n := 2000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	seed := 9
	ints := map[int]struct{}{}
	strs := map[string]struct{}{}
	for i := 0; i < n; i++ {
		seed = (seed*1103515245 + 12345) % 2147483648
		ints[seed%(n*4)] = struct{}{}
		if i%4 == 0 {
			strs["w"+strconv.Itoa(seed%(n*2))] = struct{}{}
		}
	}
	hits, shits := 0, 0
	for i := 0; i < n; i++ {
		seed = (seed*1103515245 + 12345) % 2147483648
		if _, ok := ints[seed%(n*4)]; ok {
			hits++
		}
		if i%4 == 0 {
			if _, ok := strs["w"+strconv.Itoa(seed%(n*2))]; ok {
				shits++
			}
		}
	}
	fmt.Printf("ints %d, hits %d, strs %d, hits %d\n", len(ints), hits, len(strs), shits)
}
