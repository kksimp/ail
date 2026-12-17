use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let n = text.matches("the").count();
    let swapped = text.replace("the", "THE");
    let m = swapped.matches("THE").count();
    let first = text.find("Mallory").map(|i| i as i64).unwrap_or(-1);
    let last = text.rfind("weather").map(|i| i as i64).unwrap_or(-1);
    println!("the {}, THE {}, length {}, first {}, last {}", n, m, swapped.len(), first, last);
}
