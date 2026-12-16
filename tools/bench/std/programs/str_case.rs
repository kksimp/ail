use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let (mut total, mut trimmed, mut starts) = (0usize, 0usize, 0usize);
    for line in text.lines() {
        let t = line.trim();
        let up = t.to_uppercase();
        let lo = t.to_lowercase();
        trimmed += line.len() - t.len();
        total += up.len() + lo.len();
        if up.starts_with("THE ") {
            starts += 1;
        }
    }
    println!("total {}, trimmed {}, starts {}", total, trimmed, starts);
}
