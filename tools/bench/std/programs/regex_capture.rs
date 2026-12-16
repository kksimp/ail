use regex::Regex;
use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let re = Regex::new(r"([a-z]+)([0-9]+)@([a-z]+)\.(com|org)").unwrap();
    let (mut count, mut users, mut orgs, mut num) = (0i64, 0usize, 0i64, 0i64);
    for c in re.captures_iter(&text) {
        count += 1;
        users += c[1].len();
        num += c[2].parse::<i64>().unwrap_or(0);
        if &c[4] == "org" {
            orgs += 1;
        }
    }
    println!("matches {}, user bytes {}, numbers {}, org {}", count, users, num, orgs);
}
