use std::env;
use std::fmt::Write;

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(100000);
    let mut s = String::new();
    for i in 0..n {
        writeln!(s, "{},\"name, {}\",{},\"say \"\"hi\"\" {}\"", i, i, i % 97, i % 5).unwrap();
    }
    let mut rd = csv::ReaderBuilder::new().has_headers(false).from_reader(s.as_bytes());
    let (mut rows, mut qty, mut chars) = (0, 0i64, 0usize);
    for r in rd.records() {
        let r = r.unwrap();
        rows += 1;
        qty += r[2].parse::<i64>().unwrap_or(0);
        chars += r[1].len() + r[3].len();
    }
    println!("rows {}, qty {}, chars {}", rows, qty, chars);
}
