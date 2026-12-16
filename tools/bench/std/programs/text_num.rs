use std::env;
use std::fs;

fn main() {
    let text = fs::read_to_string(env::args().last().unwrap()).unwrap();
    let (mut isum, mut fsum, mut n) = (0i64, 0f64, 0usize);
    for line in text.lines() {
        let mut it = line.split(' ');
        isum += it.next().unwrap().parse::<i64>().unwrap_or(0);
        fsum += it.next().unwrap().parse::<f64>().unwrap_or(0.0);
        n += 1;
    }
    println!("lines {}, int sum {}, float sum {:.3}", n, isum, fsum);
}
