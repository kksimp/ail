use std::env;
use std::fs::{self, File};
use std::io::{BufWriter, Write};

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(5000000);
    let p = env::temp_dir().join("stdbench-write-rust.txt");
    let mut w = BufWriter::new(File::create(&p).unwrap());
    for i in 0..n {
        writeln!(w, "{},{},name{}", i, i * 7, i % 100).unwrap();
    }
    w.flush().unwrap();
    drop(w);
    let bytes = fs::metadata(&p).unwrap().len();
    fs::remove_file(&p).unwrap();
    println!("lines {}, bytes {}", n, bytes);
}
