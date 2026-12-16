use serde_json::Value;
use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let (mut n, mut books, mut ids, mut value) = (0i64, 0i64, 0i64, 0f64);
    for line in text.lines() {
        let d: Value = serde_json::from_str(line).unwrap();
        n += 1;
        ids += d["id"].as_i64().unwrap_or(0);
        if d["kind"].as_str() == Some("book") {
            books += 1;
        }
        value += d["price"].as_f64().unwrap_or(0.0) * d["qty"].as_f64().unwrap_or(0.0);
    }
    println!("records {}, books {}, ids {}, value {:.2}", n, books, ids, value);
}
