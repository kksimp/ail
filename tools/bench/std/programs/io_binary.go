package main

import (
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strconv"
)

func main() {
	n := 4000
	if len(os.Args) > 1 {
		n, _ = strconv.Atoi(os.Args[1])
	}
	p := filepath.Join(os.TempDir(), "stdbench-binary-go.bin")
	buf := make([]byte, 65536)
	for j := range buf {
		buf[j] = byte(j * 31 % 256)
	}
	f, err := os.Create(p)
	if err != nil {
		panic(err)
	}
	for i := 0; i < n; i++ {
		buf[0] = byte(i % 256)
		buf[1] = byte(i / 256 % 256)
		f.Write(buf)
	}
	f.Close()
	f, _ = os.Open(p)
	total, sum := 0, 0
	for {
		k, err := io.ReadFull(f, buf)
		if k > 0 {
			total += k
			sum += int(buf[0]) + int(buf[1])*256 + int(buf[k-1])
		}
		if err != nil {
			break
		}
	}
	f.Close()
	os.Remove(p)
	fmt.Printf("bytes %d, check %d\n", total, sum)
}
