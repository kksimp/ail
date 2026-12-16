use regex::Regex;
use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let re = Regex::new(r"apple|banana|cherry").unwrap();
    let (mut count, mut total) = (0usize, 0usize);
    for m in re.find_iter(&text) {
        count += 1;
        total += m.end() - m.start();
    }
    println!("matches {}, length {}", count, total);
}
