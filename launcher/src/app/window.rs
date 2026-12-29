//! The window: any size from small to full screen. What is in it grows and shrinks along, so it always looks right.
use super::*;

/// The size everything was drawn for.
pub(crate) const NORMAL: Vec2 = Vec2::new(1160.0, 700.0);
/// No page gets less room than this, in its own units: below it, everything is drawn smaller.
const LEAST: Vec2 = Vec2::new(1000.0, 620.0);
pub(crate) const SMALLEST: Vec2 = Vec2::new(700.0, 434.0);
const STEPS: [f32; 8] = [0.62, 0.7, 0.85, 1.0, 1.15, 1.3, 1.5, 1.75];

pub(super) struct Window {
    pub full: bool,
    asked: bool,
    seen: Vec2,
    since: Instant,
}

impl Window {
    pub fn new(full: bool) -> Self {
        Self { full, asked: false, seen: Vec2::ZERO, since: Instant::now() }
    }
}

/// The window's size without any zoom.
fn natural(ctx: &egui::Context) -> Vec2 {
    let native = ctx.input(|i| i.viewport().native_pixels_per_point).unwrap_or(1.0);
    ctx.screen_rect().size() * ctx.pixels_per_point() / native
}

/// How big things are drawn in a window of this size. `wish` is the setting, 1 = normal.
fn zoom_for(size: Vec2, wish: f32) -> f32 {
    let room = (size.x / NORMAL.x).min(size.y / NORMAL.y);
    // a bigger window makes things bigger, and gives them more room as well
    let grown = if room > 1.0 { 1.0 + (room - 1.0) * 0.62 } else { 1.0 };
    let most = (size.x / LEAST.x).min(size.y / LEAST.y);
    (grown * wish).min(most).clamp(0.45, 4.0)
}

impl LauncherApp {
    pub(super) fn tick_window(&mut self, ctx: &egui::Context) {
        let size = natural(ctx);
        if size.x < 50.0 || size.y < 50.0 {
            return; // put away
        }
        let zoom = zoom_for(size, self.cfg.ui_size);
        if (zoom - ctx.zoom_factor()).abs() > 0.004 {
            ctx.set_zoom_factor(zoom);
        }
        if let Some(full) = ctx.input(|i| i.viewport().fullscreen) {
            // the real window decides, but not before it had time to do what was asked
            if self.window.since.elapsed() > Duration::from_millis(700) {
                self.window.full = full;
            }
        }
        if !self.window.asked {
            self.window.asked = true;
            if self.window.full {
                ctx.send_viewport_cmd(egui::ViewportCommand::Fullscreen(true));
                self.window.since = Instant::now();
            }
            self.keep_on_top(ctx);
        }
        // remember a size that was chosen by hand, once it stays
        if !self.window.full && size != self.window.seen {
            self.window.seen = size;
            self.window.since = Instant::now();
        } else if !self.window.full && self.cfg.keep_size && self.window.since.elapsed() > Duration::from_millis(900) {
            let now = [size.x.round(), size.y.round()];
            if self.cfg.window_size != now {
                self.cfg.window_size = now;
                self.cfg.save();
            }
        }
        let (f11, more, less, normal) = ctx.input_mut(|i| {
            let ctrl = egui::Modifiers::COMMAND;
            (
                i.consume_key(egui::Modifiers::NONE, egui::Key::F11),
                i.consume_key(ctrl, egui::Key::Plus) || i.consume_key(ctrl, egui::Key::Equals),
                i.consume_key(ctrl, egui::Key::Minus),
                i.consume_key(ctrl, egui::Key::Num0),
            )
        });
        if f11 {
            self.set_full(ctx, !self.window.full);
        }
        if more || less {
            self.step_size(ctx, more);
        }
        if normal {
            self.set_size(ctx, 1.0);
        }
    }

    pub(super) fn set_full(&mut self, ctx: &egui::Context, full: bool) {
        self.window.full = full;
        self.window.since = Instant::now();
        ctx.send_viewport_cmd(egui::ViewportCommand::Fullscreen(full));
        logbook::detail("Launcher", if full { "Full screen" } else { "Back to a window" });
    }

    pub(super) fn keep_on_top(&self, ctx: &egui::Context) {
        let level = if self.cfg.on_top { egui::WindowLevel::AlwaysOnTop } else { egui::WindowLevel::Normal };
        ctx.send_viewport_cmd(egui::ViewportCommand::WindowLevel(level));
    }

    /// 1 = the normal size. Leaves full screen.
    pub(super) fn set_size(&mut self, ctx: &egui::Context, scale: f32) {
        if self.window.full {
            self.set_full(ctx, false);
        }
        let screen = ctx.input(|i| i.viewport().monitor_size).map_or(Vec2::splat(9999.0), |s| s * ctx.zoom_factor());
        let size = (NORMAL * scale).min(screen - Vec2::new(8.0, 48.0)).max(SMALLEST);
        // the command counts in the zoomed units
        ctx.send_viewport_cmd(egui::ViewportCommand::InnerSize(size / ctx.zoom_factor()));
    }

    pub(super) fn size_now(&self, ctx: &egui::Context) -> f32 {
        let s = natural(ctx);
        (s.x / NORMAL.x).min(s.y / NORMAL.y)
    }

    pub(super) fn step_size(&mut self, ctx: &egui::Context, bigger: bool) {
        let now = if self.window.full { 1.75 } else { self.size_now(ctx) };
        let next = if bigger { STEPS.iter().find(|s| **s > now + 0.02) } else { STEPS.iter().rev().find(|s| **s < now - 0.02) };
        if let Some(s) = next.filter(|_| !(bigger && self.window.full)) {
            self.set_size(ctx, *s);
        }
    }

    /// The window has no frame of its own, so its edges are caught here.
    pub(super) fn resize_edges(&self, ctx: &egui::Context, screen: Rect) {
        if self.window.full {
            return;
        }
        use egui::{CursorIcon as C, ResizeDirection as D};
        let (e, k) = (5.0, 16.0);
        let (l, r, t, b) = (screen.left(), screen.right(), screen.top(), screen.bottom());
        let edges = [
            ("n", Rect::from_min_max(Pos2::new(l + k, t), Pos2::new(r - k, t + e)), D::North, C::ResizeVertical),
            ("s", Rect::from_min_max(Pos2::new(l + k, b - e), Pos2::new(r - k, b)), D::South, C::ResizeVertical),
            ("w", Rect::from_min_max(Pos2::new(l, t + k), Pos2::new(l + e, b - k)), D::West, C::ResizeHorizontal),
            ("e", Rect::from_min_max(Pos2::new(r - e, t + k), Pos2::new(r, b - k)), D::East, C::ResizeHorizontal),
            ("nw", Rect::from_min_max(Pos2::new(l, t), Pos2::new(l + e + 2.0, t + e + 2.0)), D::NorthWest, C::ResizeNwSe),
            ("ne", Rect::from_min_max(Pos2::new(r - e - 2.0, t), Pos2::new(r, t + e + 2.0)), D::NorthEast, C::ResizeNeSw),
            ("sw", Rect::from_min_max(Pos2::new(l, b - k), Pos2::new(l + k, b)), D::SouthWest, C::ResizeNeSw),
            ("se", Rect::from_min_max(Pos2::new(r - k, b - k), Pos2::new(r, b)), D::SouthEast, C::ResizeNwSe),
        ];
        for (id, area, way, cursor) in edges {
            egui::Area::new(egui::Id::new(("edge", id))).fixed_pos(area.min).order(egui::Order::Foreground).show(ctx, |ui| {
                let (_, resp) = ui.allocate_exact_size(area.size(), Sense::drag());
                if resp.hovered() || resp.dragged() {
                    ctx.set_cursor_icon(cursor);
                }
                if resp.drag_started() {
                    ctx.send_viewport_cmd(egui::ViewportCommand::BeginResize(way));
                }
            });
        }
    }

    /// The part of the window you can move it by. Twice quickly: full screen.
    pub(super) fn drag_area(&mut self, ui: &egui::Ui, ctx: &egui::Context, full: Rect) {
        let resp = ui.interact(full, ui.id().with("drag"), Sense::click_and_drag());
        if resp.drag_started() && !self.window.full {
            ctx.send_viewport_cmd(egui::ViewportCommand::StartDrag);
        }
        if resp.double_clicked() {
            self.set_full(ctx, !self.window.full);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn always_enough_room() {
        for (w, h) in [(700.0, 434.0), (820.0, 500.0), (1000.0, 620.0), (1160.0, 700.0), (1600.0, 700.0), (700.0, 1400.0), (1920.0, 1080.0), (2560.0, 1440.0), (3840.0, 2160.0), (3440.0, 1440.0)] {
            for wish in [0.8, 1.0, 1.3] {
                let z = zoom_for(Vec2::new(w, h), wish);
                assert!(w / z >= 999.0 && h / z >= 619.0, "{w}x{h} at {wish}: {z}");
            }
        }
        assert_eq!(zoom_for(NORMAL, 1.0), 1.0);
        assert!(zoom_for(Vec2::new(1920.0, 1080.0), 1.0) > 1.25);
    }
}
