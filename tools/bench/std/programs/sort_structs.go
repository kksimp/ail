package main

import (
	"cmp"
	"fmt"
	"os"
	"slices"
	"strconv"
)

type rec struct {
	key  int
	name string
}

func main() {
	n := 1000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	seed := 33
	recs := make([]rec, 0)
	for i := 0; i < n; i++ {
		seed = (seed*1103515245 + 12345) % 2147483648
		recs = append(recs, rec{seed % 1000, "n" + strconv.Itoa((seed>>8)%100000)})
	}
	slices.SortFunc(recs, func(a, b rec) int {
		if c := cmp.Compare(a.key, b.key); c != 0 {
			return c
		}
		return cmp.Compare(a.name, b.name)
	})
	chk := 0
	for i := 0; i < n; i += 100 {
		chk = (chk*31 + recs[i].key + len(recs[i].name)) % 1000000007
	}
	f, l := recs[0], recs[n-1]
	fmt.Printf("records %d, first %d %s, last %d %s, check %d\n", n, f.key, f.name, l.key, l.name, chk)
}
