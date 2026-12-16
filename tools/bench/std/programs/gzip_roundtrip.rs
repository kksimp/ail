use flate2::read::GzDecoder;
use flate2::write::GzEncoder;
use flate2::{Compression, Crc};
use std::env;
use std::io::{Read, Write};

fn main() {
    let n: usize = env::args().nth(1).and_then(|a| a.parse().ok()).unwrap_or(400000);
    let w = ["the", "of", "and", "to", "in", "fox", "jumps", "lazy", "dog", "river", "stone", "moss"];
    let mut seed = 7usize;
    let mut ws = Vec::with_capacity(n);
    for _ in 0..n {
        seed = (seed * 3877 + 29573) % 139968;
        ws.push(w[seed % w.len()]);
    }
    let text = ws.join(" ").into_bytes();
    let mut enc = GzEncoder::new(Vec::new(), Compression::default());
    enc.write_all(&text).unwrap();
    let packed = enc.finish().unwrap();
    let mut back = Vec::new();
    GzDecoder::new(&packed[..]).read_to_end(&mut back).unwrap();
    let mut crc = Crc::new();
    crc.update(&text);
    println!("bytes {}, crc {}, round trip {}", text.len(), crc.sum(), back == text);
}
