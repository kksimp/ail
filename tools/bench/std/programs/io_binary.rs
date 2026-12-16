use std::env;
use std::fs::{self, File};
use std::io::{Read, Write};

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(4000);
    let p = env::temp_dir().join("stdbench-binary-rust.bin");
    let mut buf = vec![0u8; 65536];
    for j in 0..65536 {
        buf[j] = (j * 31 % 256) as u8;
    }
    let mut f = File::create(&p).unwrap();
    for i in 0..n {
        buf[0] = (i % 256) as u8;
        buf[1] = (i / 256 % 256) as u8;
        f.write_all(&buf).unwrap();
    }
    drop(f);
    let mut f = File::open(&p).unwrap();
    let (mut total, mut sum) = (0i64, 0i64);
    loop {
        let k = f.read(&mut buf).unwrap();
        if k == 0 {
            break;
        }
        total += k as i64;
        sum += buf[0] as i64 + buf[1] as i64 * 256 + buf[k - 1] as i64;
    }
    fs::remove_file(&p).unwrap();
    println!("bytes {}, check {}", total, sum);
}
