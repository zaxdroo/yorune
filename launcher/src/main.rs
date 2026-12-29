#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod app;
mod builds;
mod data_dir;
mod lang;
mod lang_table;
mod launcher_cfg;
mod modules;
mod poses;
mod self_update;
mod theme;
mod ui_config;
mod updater;
mod win;

fn main() -> eframe::Result<()> {
    let options = eframe::NativeOptions {
        viewport: eframe::egui::ViewportBuilder::default()
            .with_title("Yorune")
            .with_inner_size([1160.0, 700.0])
            .with_min_inner_size([1000.0, 620.0])
            .with_decorations(false)
            .with_icon(theme::app_icon()),
        centered: true,
        ..Default::default()
    };
    eframe::run_native("Yorune", options, Box::new(|cc| Ok(Box::new(app::LauncherApp::new(cc)))))
}
