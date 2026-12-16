use rustc_hash::FxHashSet as HashSet;
use std::env;

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(2000000);
    let mut seed = 9i64;
    let mut ints: HashSet<i64> = HashSet::default();
    let mut strs: HashSet<String> = HashSet::default();
    for i in 0..n {
        seed = (seed * 1103515245 + 12345) % 2147483648;
        ints.insert(seed % (n * 4));
        if i % 4 == 0 {
            strs.insert(format!("w{}", seed % (n * 2)));
        }
    }
    let (mut hits, mut shits) = (0, 0);
    for i in 0..n {
        seed = (seed * 1103515245 + 12345) % 2147483648;
        if ints.contains(&(seed % (n * 4))) {
            hits += 1;
        }
        if i % 4 == 0 && strs.contains(&format!("w{}", seed % (n * 2))) {
            shits += 1;
        }
    }
    println!("ints {}, hits {}, strs {}, hits {}", ints.len(), hits, strs.len(), shits);
}
