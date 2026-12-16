use std::env;

struct Rec {
    key: i64,
    name: String,
}

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(1000000);
    let mut seed = 33i64;
    let mut recs = Vec::new();
    for _ in 0..n {
        seed = (seed * 1103515245 + 12345) % 2147483648;
        recs.push(Rec { key: seed % 1000, name: format!("n{}", (seed >> 8) % 100000) });
    }
    recs.sort_by(|a, b| a.key.cmp(&b.key).then_with(|| a.name.cmp(&b.name)));
    let mut chk = 0i64;
    for i in (0..n as usize).step_by(100) {
        chk = (chk * 31 + recs[i].key + recs[i].name.len() as i64) % 1000000007;
    }
    let (f, l) = (&recs[0], &recs[n as usize - 1]);
    println!("records {}, first {} {}, last {} {}, check {}", n, f.key, f.name, l.key, l.name, chk);
}
