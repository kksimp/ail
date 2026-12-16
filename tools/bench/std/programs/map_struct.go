package main

import (
	"fmt"
	"os"
	"strconv"
)

type account struct{ balance, deposits, last int }

func main() {
	n := 3000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	accts := map[int]*account{}
	seed := 3
	for i := 0; i < n; i++ {
		seed = (seed*1103515245 + 12345) % 2147483648
		id := (seed >> 4) % 100000
		amount := seed%1000 - 400
		a, ok := accts[id]
		if !ok {
			a = &account{}
			accts[id] = a
		}
		a.balance += amount
		if amount > 0 {
			a.deposits++
		}
		a.last = i
	}
	balance, deposits, last := 0, 0, 0
	for _, a := range accts {
		balance += a.balance
		deposits += a.deposits
		if a.last > last {
			last = a.last
		}
	}
	fmt.Printf("accounts %d, balance %d, deposits %d, last %d\n", len(accts), balance, deposits, last)
}
