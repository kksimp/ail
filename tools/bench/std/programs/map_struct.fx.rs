use rustc_hash::FxHashMap as HashMap;
use std::env;

#[derive(Default)]
struct Account {
    balance: i64,
    deposits: i64,
    last: i64,
}

fn main() {
    let n: i64 = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(3000000);
    let mut accts: HashMap<i64, Account> = HashMap::default();
    let mut seed = 3i64;
    for i in 0..n {
        seed = (seed * 1103515245 + 12345) % 2147483648;
        let id = (seed >> 4) % 100000;
        let amount = seed % 1000 - 400;
        let a = accts.entry(id).or_default();
        a.balance += amount;
        if amount > 0 {
            a.deposits += 1;
        }
        a.last = i;
    }
    let (mut balance, mut deposits, mut last) = (0i64, 0i64, 0i64);
    for a in accts.values() {
        balance += a.balance;
        deposits += a.deposits;
        last = last.max(a.last);
    }
    println!("accounts {}, balance {}, deposits {}, last {}", accts.len(), balance, deposits, last);
}
