use std::env;
use std::fmt::Write;

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(2000000);
    let mut s = String::new();
    for i in 0..n {
        write!(s, "item {}: {};", i, i * 3).unwrap();
    }
    println!("length {}, tail {}", s.len(), &s[s.len() - 20..]);
}
