use rustc_hash::FxHashMap as HashMap;
use std::env;

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(1000000);
    let mut m: HashMap<i64, i64> = HashMap::default();
    for i in 0..n {
        m.insert(i * 7 + 3, i);
    }
    let (mut total, mut big) = (0i64, 0i64);
    for _ in 0..20 {
        for (k, v) in &m {
            total += k * 3 + v;
            if *v > n / 2 {
                big += 1;
            }
        }
    }
    println!("entries {}, total {}, big {}", m.len(), total, big);
}
