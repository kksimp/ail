package main

import (
	"bufio"
	"bytes"
	"encoding/json"
	"fmt"
	"os"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	n, books, ids, value := 0, 0, 0, 0.0
	sc := bufio.NewScanner(bytes.NewReader(b))
	for sc.Scan() {
		var d map[string]interface{}
		if err := json.Unmarshal(sc.Bytes(), &d); err != nil {
			panic(err)
		}
		n++
		id, _ := d["id"].(float64)
		ids += int(id)
		if k, _ := d["kind"].(string); k == "book" {
			books++
		}
		p, _ := d["price"].(float64)
		q, _ := d["qty"].(float64)
		value += p * q
	}
	fmt.Printf("records %d, books %d, ids %d, value %.2f\n", n, books, ids, value)
}
