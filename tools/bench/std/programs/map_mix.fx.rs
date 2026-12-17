use rustc_hash::FxHashMap as HashMap;
use std::env;

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(4000000);
    let keys = n / 2 + 1;
    let mut m: HashMap<i64, i64> = HashMap::default();
    let (mut seed, mut found, mut hits, mut removed) = (7i64, 0i64, 0i64, 0i64);
    for i in 0..n {
        seed = (seed * 1103515245 + 12345) % 2147483648;
        let k = (seed >> 4) % keys;
        let op = seed % 4;
        if op < 2 {
            m.insert(k, i);
        } else if op == 2 {
            if let Some(v) = m.get(&k) {
                found += v % 1000;
                hits += 1;
            }
        } else if m.remove(&k).is_some() {
            removed += 1;
        }
    }
    let sum: i64 = m.iter().map(|(k, v)| k * 3 + v).sum();
    println!("size {}, hits {}, found {}, removed {}, sum {}", m.len(), hits, found, removed, sum);
}
