use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let (mut chars, mut wide, mut spaces, mut sum) = (0i64, 0i64, 0i64, 0i64);
    for c in text.chars() {
        chars += 1;
        let code = c as i64;
        if code > 127 {
            wide += 1;
        }
        if c == ' ' {
            spaces += 1;
        }
        sum = (sum + code * (chars % 7 + 1)) % 1000000007;
    }
    println!("bytes {}, chars {}, non-ascii {}, spaces {}, check {}", text.len(), chars, wide, spaces, sum);
}
