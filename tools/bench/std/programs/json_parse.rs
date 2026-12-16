use serde_json::Value;
use std::env;

fn totals(doc: &Value) -> (i64, i64) {
    let (mut ids, mut oks) = (0, 0);
    for item in doc.as_array().unwrap() {
        ids += item["id"].as_i64().unwrap_or(0);
        if item["ok"].as_bool().unwrap_or(false) {
            oks += 1;
        }
    }
    (ids, oks)
}

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(50000);
    let mut parts = Vec::with_capacity(n);
    for i in 0..n {
        let flag = if i % 3 == 0 { "true" } else { "false" };
        parts.push(format!("{{\"id\":{},\"name\":\"item-{}\",\"tags\":[\"a\",\"b{}\"],\"ok\":{}}}", i, i, i % 7, flag));
    }
    let text = format!("[{}]", parts.join(","));
    let doc: Value = serde_json::from_str(&text).unwrap();
    let (ids, oks) = totals(&doc);
    let again: Value = serde_json::from_str(&serde_json::to_string(&doc).unwrap()).unwrap();
    let (ids2, oks2) = totals(&again);
    println!("records {}, id sum {}, ok {}, round trip {}", n, ids, oks, ids == ids2 && oks == oks2);
}
