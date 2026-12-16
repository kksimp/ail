use std::env;

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(3000000);
    let mut seed = 21i64;
    let mut xs: Vec<f64> = Vec::new();
    for _ in 0..n {
        seed = (seed * 1103515245 + 12345) % 2147483648;
        xs.push((seed % 2000000 - 1000000) as f64 / 7.0);
    }
    let mut sorted = xs.clone();
    sorted.sort_by(|a, b| a.total_cmp(b));
    let mut chk = 0i64;
    for i in (0..n as usize).step_by(1000) {
        chk = (chk * 31 + (sorted[i] * 1000.0) as i64) % 1000000007;
    }
    println!("floats {}, first {:.4}, last {:.4}, check {}", n, sorted[0], sorted[n as usize - 1], chk);
}
