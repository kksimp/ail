use std::env;
use std::fs;

fn main() {
    let data = fs::read(env::args().last().unwrap()).unwrap();
    let lines = data.iter().filter(|&&b| b == b'\n').count();
    println!("bytes {}, lines {}", data.len(), lines);
}
