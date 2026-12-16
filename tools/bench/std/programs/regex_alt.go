package main

import (
	"fmt"
	"os"
	"regexp"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	re := regexp.MustCompile(`apple|banana|cherry`)
	count, total := 0, 0
	for _, m := range re.FindAllIndex(b, -1) {
		count++
		total += m[1] - m[0]
	}
	fmt.Printf("matches %d, length %d\n", count, total)
}
