package main

import (
	"encoding/json"
	"fmt"
	"os"
)

type stats struct {
	objects, arrays, strings, numbers, other, textBytes int
	sum                                                 float64
}

func walk(v interface{}, s *stats) {
	switch x := v.(type) {
	case map[string]interface{}:
		s.objects++
		for _, y := range x {
			walk(y, s)
		}
	case []interface{}:
		s.arrays++
		for _, y := range x {
			walk(y, s)
		}
	case string:
		s.strings++
		s.textBytes += len(x)
	case float64:
		s.numbers++
		s.sum += x
	default:
		s.other++
	}
}

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	var doc interface{}
	if err := json.Unmarshal(b, &doc); err != nil {
		panic(err)
	}
	var s stats
	walk(doc, &s)
	out, _ := json.Marshal(doc)
	fmt.Printf("objects %d, arrays %d, strings %d (%d bytes), numbers %d, other %d\n",
		s.objects, s.arrays, s.strings, s.textBytes, s.numbers, s.other)
	fmt.Printf("sum %.2f, written %d\n", s.sum, len(out))
}
