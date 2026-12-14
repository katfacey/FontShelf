#![windows_subsystem = "windows"]
// All callbacks run on the window's single UI thread.
extern "C" {
    fn run() -> i32;
    fn set_scroll(position: i32, total: i32, page: i32);
    fn redraw();
    fn apply_theme(dark: i32, mode: i32);
    fn system_dark() -> i32;
    fn save_theme(mode: i32);
    fn paint_row(index: i32, y: i32, height: i32, selected: i32);
}

static mut COUNT: i32 = 0;
static mut PAGE: i32 = 1;
static mut OFFSET: i32 = 0;
static mut ROW: i32 = 80;
static mut SELECTION: i32 = -1;
static mut MODE: i32 = 0;

fn bound(value: i32, low: i32, high: i32) -> i32 {
    if value < low { return low; }
    if value > high { return high; }
    return value;
}

#[no_mangle]
pub unsafe extern "C" fn scroll_to(value: i32) {
    let total: i32 = COUNT * ROW;
    let mut end: i32 = total - PAGE;
    if end < 0 { end = 0; }
    OFFSET = bound(value, 0, end);
    set_scroll(OFFSET, total, PAGE);
    redraw();
}

#[no_mangle]
pub unsafe extern "C" fn resize(count: i32, page: i32, row: i32) {
    let first: i32 = OFFSET / ROW;
    COUNT = count;
    ROW = row;
    PAGE = page;
    scroll_to(first * ROW);
}

#[no_mangle]
pub unsafe extern "C" fn navigate(action: i32, steps: i32) {
    let mut delta: i32 = ROW / 3;
    if action == 1 { delta = PAGE; }
    if action == 2 {
        if steps < 0 { scroll_to(0); }
        else { scroll_to(COUNT * ROW); }
        return;
    }
    scroll_to(OFFSET + delta * steps);
}

#[no_mangle]
pub unsafe extern "C" fn select_row(y: i32) {
    let index: i32 = (OFFSET + y) / ROW;
    if index < COUNT { SELECTION = index; }
    redraw();
}

#[no_mangle]
pub unsafe extern "C" fn render() {
    let mut index: i32 = OFFSET / ROW;
    let mut y: i32 = index * ROW - OFFSET;
    while index < COUNT && y < PAGE {
        let mut selected: i32 = 0;
        if index == SELECTION { selected = 1; }
        paint_row(index, y, ROW, selected);
        index += 1;
        y += ROW;
    }
}

#[no_mangle]
pub unsafe extern "C" fn change_theme(mode: i32, persist: i32) {
    MODE = bound(mode, 0, 2);
    if persist != 0 { save_theme(MODE); }
    refresh_theme();
}

#[no_mangle]
pub unsafe extern "C" fn refresh_theme() {
    let mut dark: i32 = 0;
    if MODE == 0 { dark = system_dark(); }
    if MODE == 2 { dark = 1; }
    apply_theme(dark, MODE);
    redraw();
}

fn main() {
    std::process::exit(unsafe { run() });
}
