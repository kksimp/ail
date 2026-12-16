use std::env;
use url::Url;

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(100000);
    let (mut ports, mut chars) = (0u64, 0usize);
    for i in 0..n {
        let s = format!("https://host{}.example.com:{}/a/b{}?q={}&r=x#f{}", i % 50, 8000 + i % 100, i, i, i);
        let u = Url::parse(&s).unwrap();
        ports += u.port().unwrap_or(0) as u64;
        chars += u.host_str().unwrap_or("").len() + u.path().len() + u.query().unwrap_or("").len()
            + u.fragment().unwrap_or("").len();
    }
    println!("urls {}, ports {}, chars {}", n, ports, chars);
}
