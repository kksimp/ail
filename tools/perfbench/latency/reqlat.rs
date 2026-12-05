// Twin of reqlat.ail: owned Strings and Vecs, one request timed at a time.
use std::time::Instant;

struct Session { name: String, tags: Vec<String>, vals: Vec<i64> }

fn make(id: i64, i: i64) -> Session {
    let mut tags = Vec::new();
    for j in 0..4 { tags.push(format!("t{}-{}", j, id)); }
    let mut vals = Vec::new();
    for j in 0..16 { vals.push(id * 16 + j + i); }
    Session { name: format!("user-{}-{}", id, i), tags, vals }
}

fn weigh(s: &Session) -> i64 {
    let mut t = s.name.len() as i64;
    for g in &s.tags { t += g.len() as i64; }
    for v in &s.vals { t += *v; }
    t
}

fn pct(v: &[i64], p: usize) -> i64 { v[(v.len() - 1) * p / 1000] }

fn main() {
    let args: Vec<String> = std::env::args().collect();
    let n: usize = args.get(1).and_then(|a| a.parse().ok()).unwrap_or(2000000);
    let k: i64 = args.get(2).and_then(|a| a.parse().ok()).unwrap_or(200000);
    let mut sessions: Vec<Session> = (0..k).map(|id| make(id, 0)).collect();
    let mut lat = vec![0i64; n];
    let (mut x, mut sum) = (12345i64, 0i64);
    let clock = Instant::now();
    for i in 0..n {
        let t0 = clock.elapsed().as_nanos() as i64;
        x = (x * 1103515245 + 12345) % 2147483648;
        let id = x % k;
        let s = make(id, i as i64);
        sum += weigh(&s);
        sessions[id as usize] = s;
        lat[i] = clock.elapsed().as_nanos() as i64 - t0;
    }
    lat.sort_unstable();
    println!("checksum {}", sum);
    eprintln!("lat_ns p50 {} p99 {} p999 {} max {}", pct(&lat, 500), pct(&lat, 990), pct(&lat, 999), lat[n - 1]);
}
