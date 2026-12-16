package main

import (
	"fmt"
	"os"
	"regexp"
	"strconv"
)

func main() {
	b, err := os.ReadFile(os.Args[len(os.Args)-1])
	if err != nil {
		panic(err)
	}
	text := string(b)
	re := regexp.MustCompile(`([a-z]+)([0-9]+)@([a-z]+)\.(com|org)`)
	count, users, orgs, num := 0, 0, 0, 0
	for _, m := range re.FindAllStringSubmatchIndex(text, -1) {
		count++
		users += m[3] - m[2]
		v, _ := strconv.Atoi(text[m[4]:m[5]])
		num += v
		if text[m[8]:m[9]] == "org" {
			orgs++
		}
	}
	fmt.Printf("matches %d, user bytes %d, numbers %d, org %d\n", count, users, num, orgs)
}
