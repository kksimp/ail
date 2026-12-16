package main

import (
	"bufio"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
)

func main() {
	n := 5000000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	p := filepath.Join(os.TempDir(), "stdbench-write-go.txt")
	f, err := os.Create(p)
	if err != nil {
		panic(err)
	}
	w := bufio.NewWriter(f)
	for i := 0; i < n; i++ {
		fmt.Fprintf(w, "%d,%d,name%d\n", i, i*7, i%100)
	}
	w.Flush()
	f.Close()
	st, _ := os.Stat(p)
	os.Remove(p)
	fmt.Printf("lines %d, bytes %d\n", n, st.Size())
}
