use regex::Regex;
use std::env;

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(100000);
    let w = ["alpha7", "beta42", "gamma", "delta1234", "eps", "zeta99", "eta12345", "theta", "iota3", "kappa808"];
    let mut seed = 11usize;
    let mut ws = Vec::with_capacity(n);
    for _ in 0..n {
        seed = (seed * 3877 + 29573) % 139968;
        ws.push(w[seed % w.len()]);
    }
    let text = ws.join(" ");
    let tok = Regex::new(r"[a-z]+[0-9]{2,4}").unwrap();
    let (mut count, mut total) = (0, 0);
    for m in tok.find_iter(&text) {
        count += 1;
        total += m.as_str().len();
    }
    let swapped = Regex::new(r"[aeiou]").unwrap().replace_all(&text, "_");
    println!("tokens {}, token bytes {}, replaced {} {}", count, total, swapped.len(), &swapped[..30]);
}
