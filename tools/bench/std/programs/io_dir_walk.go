package main

import (
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"strings"
)

func main() {
	files, txt, total := 0, 0, int64(0)
	filepath.WalkDir(os.Args[len(os.Args)-1], func(p string, d fs.DirEntry, err error) error {
		if err != nil || d.IsDir() {
			return err
		}
		info, err := d.Info()
		if err != nil {
			return err
		}
		files++
		total += info.Size()
		if strings.HasSuffix(p, ".txt") {
			txt++
		}
		return nil
	})
	fmt.Printf("files %d, txt %d, bytes %d\n", files, txt, total)
}
