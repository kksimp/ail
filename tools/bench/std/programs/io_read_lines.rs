use std::env;
use std::fs::File;
use std::io::{BufRead, BufReader};

fn main() {
    let f = File::open(env::args().last().unwrap()).unwrap();
    let (mut lines, mut chars, mut longest) = (0usize, 0usize, 0usize);
    for line in BufReader::new(f).lines() {
        let line = line.unwrap();
        lines += 1;
        chars += line.len();
        longest = longest.max(line.len());
    }
    println!("lines {}, chars {}, longest {}", lines, chars, longest);
}
