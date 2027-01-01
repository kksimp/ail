use std::env;
use std::fmt::Write;

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(100000);
    let mut s = String::new();
    for i in 0..n {
        writeln!(s, "{},\"name, {}\",{},\"say \"\"hi\"\" {}\"", i, i, i % 97, i % 5).unwrap();
    }
    let mut rd = csv::ReaderBuilder::new().has_headers(false).from_reader(s.as_bytes());
    // All rows are kept, as `csv.parse` returns them.
    let all: Vec<csv::StringRecord> = rd.records().map(|r| r.unwrap()).collect();
    let (mut qty, mut chars) = (0i64, 0usize);
    for r in &all {
        qty += r[2].parse::<i64>().unwrap_or(0);
        chars += r[1].len() + r[3].len();
    }
    let rows = all.len();
    println!("rows {}, qty {}, chars {}", rows, qty, chars);
}
