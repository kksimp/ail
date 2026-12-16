package main

import (
	"fmt"
	"os"
	"strconv"
)

func main() {
	n := 1000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	m := map[int]int{}
	for i := 0; i < n; i++ {
		m[i*7+3] = i
	}
	total, big := 0, 0
	for r := 0; r < 20; r++ {
		for k, v := range m {
			total += k*3 + v
			if v > n/2 {
				big++
			}
		}
	}
	fmt.Printf("entries %d, total %d, big %d\n", len(m), total, big)
}
