#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod app;
mod builds;
mod character;
mod data_dir;
mod lang;
mod live;
mod locker;
mod lang_table;
mod launcher_cfg;
mod logbook;
mod modules;
mod news;
mod offsets;
mod own;
mod own_examples;
mod poses;
mod self_update;
mod theme;
mod ui_config;
mod updater;
mod win;

fn main() -> eframe::Result<()> {
    let clean = logbook::open();
    logbook::info("Launcher", format!("Yorune launcher {} started", self_update::version()));
    if !clean {
        logbook::warn("Launcher", "The launcher did not close normally the last time: it crashed, was ended, or the computer went off");
    }
    std::panic::set_hook(Box::new(|why| {
        let words = why.payload().downcast_ref::<&str>().map(|s| s.to_string()).or_else(|| why.payload().downcast_ref::<String>().cloned());
        let place = why.location().map_or_else(|| "an unknown place".to_owned(), |l| format!("{}:{}", l.file(), l.line()));
        logbook::problem("Launcher", format!("The launcher failed at {place}: {}", words.unwrap_or_default()));
    }));
    let cfg = launcher_cfg::LauncherConfig::load();
    let size = if cfg.keep_size { cfg.window_size } else { [1160.0, 700.0] };
    let options = eframe::NativeOptions {
        viewport: eframe::egui::ViewportBuilder::default()
            .with_title("Yorune")
            .with_inner_size(size)
            .with_min_inner_size(app::window::SMALLEST)
            .with_decorations(false)
            .with_icon(theme::app_icon()),
        centered: true,
        ..Default::default()
    };
    let done = eframe::run_native("Yorune", options, Box::new(|cc| Ok(Box::new(app::LauncherApp::new(cc)))));
    if let Err(e) = &done {
        logbook::problem("Launcher", format!("The window could not be opened: {e}"));
    }
    done
}
