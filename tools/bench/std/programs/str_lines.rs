use std::env;
use std::fs;

fn main() {
    let path = env::args().last().unwrap();
    let text = fs::read_to_string(path).unwrap();
    let lines: Vec<&str> = text.split('\n').collect();
    let (mut words, mut joined) = (0usize, 0usize);
    for line in &lines {
        let ws: Vec<&str> = line.split(' ').collect();
        words += ws.len();
        joined += ws.join(",").len();
    }
    let again = lines.join("\n");
    println!("lines {}, words {}, joined {}, same {}", lines.len(), words, joined, again.len() == text.len());
}
