use std::env;
use std::fs;
use std::path::Path;

fn walk(dir: &Path, files: &mut i64, txt: &mut i64, total: &mut u64) {
    for e in fs::read_dir(dir).unwrap() {
        let e = e.unwrap();
        let ft = e.file_type().unwrap();
        if ft.is_dir() {
            walk(&e.path(), files, txt, total);
        } else {
            *files += 1;
            *total += fs::metadata(e.path()).unwrap().len();
            if e.file_name().to_string_lossy().ends_with(".txt") {
                *txt += 1;
            }
        }
    }
}

fn main() {
    let (mut files, mut txt, mut total) = (0i64, 0i64, 0u64);
    walk(Path::new(&env::args().last().unwrap()), &mut files, &mut txt, &mut total);
    println!("files {}, txt {}, bytes {}", files, txt, total);
}
