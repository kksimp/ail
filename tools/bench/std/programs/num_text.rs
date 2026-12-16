use std::env;

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(3000000);
    let mut total = 0usize;
    let (mut a, mut b) = (String::new(), String::new());
    for i in 0..n {
        let x = i * 7919 % 1000003 - 500000;
        a = x.to_string();
        b = format!("{:.3}", x as f64 / 7.0);
        total += a.len() + b.len();
    }
    println!("total {}, last {} {}", total, a, b);
}
