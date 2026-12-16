use serde_json::Value;
use std::env;
use std::fs;

#[derive(Default)]
struct Stats {
    objects: i64,
    arrays: i64,
    strings: i64,
    numbers: i64,
    other: i64,
    text_bytes: usize,
    sum: f64,
}

fn walk(v: &Value, s: &mut Stats) {
    match v {
        Value::Object(m) => {
            s.objects += 1;
            for x in m.values() {
                walk(x, s);
            }
        }
        Value::Array(a) => {
            s.arrays += 1;
            for x in a {
                walk(x, s);
            }
        }
        Value::String(t) => {
            s.strings += 1;
            s.text_bytes += t.len();
        }
        Value::Number(n) => {
            s.numbers += 1;
            s.sum += n.as_f64().unwrap();
        }
        _ => s.other += 1,
    }
}

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let doc: Value = serde_json::from_str(&text).unwrap();
    let mut s = Stats::default();
    walk(&doc, &mut s);
    let out = serde_json::to_string(&doc).unwrap();
    println!("objects {}, arrays {}, strings {} ({} bytes), numbers {}, other {}",
             s.objects, s.arrays, s.strings, s.text_bytes, s.numbers, s.other);
    println!("sum {:.2}, written {}", s.sum, out.len());
}
