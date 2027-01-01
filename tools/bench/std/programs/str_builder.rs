use std::env;

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(2000000);
    let mut parts = Vec::new();
    for i in 0..n {
        parts.push(format!("item {}: {};", i, i * 3));
    }
    let s = parts.concat();
    println!("length {}, tail {}", s.len(), &s[s.len() - 20..]);
}
