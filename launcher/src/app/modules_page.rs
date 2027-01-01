//! The Modules page: every module of the client, on or off, its key and its settings.
use super::*;
use crate::modules::{key_name, Kind, Link, Modules, CATEGORIES};
use serde_json::Value;

pub(super) struct ModulesPage {
    pub modules: Option<Modules>,
    pub nothing_found: bool,
    last_tick: Instant,
    category: usize,
    search: String,
    chosen: usize,
    /// Waiting for a key to be pressed for the chosen module.
    listening: bool,
    /// Bring the chosen one into view.
    scroll_to: bool,
    /// When the list last changed: its rows come in one after the other.
    since: Instant,
}

impl ModulesPage {
    pub fn new() -> Self {
        let now = Instant::now();
        Self { modules: None, nothing_found: false, last_tick: now - Duration::from_secs(9), category: 0, search: String::new(), chosen: 0, listening: false, scroll_to: false, since: now }
    }

    #[cfg(feature = "shots")]
    pub fn show_for_pictures(&mut self, category: usize, module: &str, search: &str) {
        self.category = category;
        self.search = search.to_owned();
        if let Some(i) = self.modules.as_ref().and_then(|m| m.list.iter().position(|x| x.name == module)) {
            self.chosen = i;
        }
    }
}

/// The number Windows has for a key.
pub(super) fn windows_key(key: egui::Key) -> Option<i64> {
    use egui::Key as K;
    let name = key.name();
    if let [c @ (b'0'..=b'9' | b'A'..=b'Z')] = name.as_bytes() {
        return Some(i64::from(*c));
    }
    if let Some(n) = name.strip_prefix('F').and_then(|n| n.parse::<i64>().ok()).filter(|n| (1..=24).contains(n)) {
        return Some(0x6F + n);
    }
    Some(match key {
        K::Tab => 0x09,
        K::Enter => 0x0D,
        K::Space => 0x20,
        K::PageUp => 0x21,
        K::PageDown => 0x22,
        K::End => 0x23,
        K::Home => 0x24,
        K::ArrowLeft => 0x25,
        K::ArrowUp => 0x26,
        K::ArrowRight => 0x27,
        K::ArrowDown => 0x28,
        K::Insert => 0x2D,
        K::Semicolon => 0xBA,
        K::Equals => 0xBB,
        K::Comma => 0xBC,
        K::Minus => 0xBD,
        K::Period => 0xBE,
        K::Slash => 0xBF,
        K::Backtick => 0xC0,
        K::OpenBracket => 0xDB,
        K::Backslash => 0xDC,
        K::CloseBracket => 0xDD,
        K::Quote => 0xDE,
        _ => return None,
    })
}

impl LauncherApp {
    /// Keeps the settings file and a running client up to date, whichever page is open.
    pub(super) fn tick_modules(&mut self) {
        let page = &mut self.modules_page;
        if matches!(self.tab, Tab::Modules | Tab::Launch) && page.modules.is_none() {
            page.modules = Self::data_dir().map(Modules::new);
        }
        let Some(m) = &mut page.modules else { return };
        if page.last_tick.elapsed() < Duration::from_millis(120) {
            return;
        }
        page.last_tick = Instant::now();
        m.tick(self.games.iter().filter(|g| g.loaded).map(|g| g.age).max());
    }

    /// On the Play page: what is switched on, one click away from its settings.
    pub(super) fn render_active(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let Some(m) = &self.modules_page.modules else { return };
        let on: Vec<(usize, String)> = m.list.iter().enumerate().filter(|(_, x)| x.name != "ClickGui" && m.is_on(&x.name)).map(|(i, x)| (i, x.name.clone())).collect();
        // as many rows as there is room for
        let most = ((((ui.available_height() - 46.0) / 34.0).floor().max(0.0) as usize) * 4).saturating_sub(1).min(15);
        if most == 0 {
            return;
        }
        ui.add_space(12.0);
        section_label(ui, pal, &format!("{}  {}", t("MODULES THAT ARE ON"), on.len()));
        ui.add_space(2.0);
        let mut open = None;
        let mut page = false;
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 6.0);
            for (i, name) in on.iter().take(most) {
                if theme::chip(ui, pal, name, false).clicked() {
                    open = Some(*i);
                }
            }
            if theme::chip(ui, pal, if on.len() > most { "..." } else { "+" }, true).on_hover_text(t("Modules")).clicked() {
                page = true;
            }
        });
        if let Some(i) = open {
            self.modules_page.category = m.list[i].category;
            self.modules_page.chosen = i;
            self.modules_page.scroll_to = true;
        }
        if open.is_some() || page {
            self.modules_page.search.clear();
            self.modules_page.since = Instant::now();
            self.open_tab(Tab::Modules);
        }
    }

    pub(super) fn render_modules_tab(&mut self, ui: &mut egui::Ui, pal: &Palette) {
        let ctx = ui.ctx().clone();
        let animate = self.cfg.mascot_animated;
        let Some(mut m) = self.modules_page.modules.take() else { return };
        let page = &mut self.modules_page;
        if m.waiting() {
            ctx.request_repaint_after(Duration::from_millis(130));
        }

        // ---- title, what happens to changes, and the search
        ui.horizontal(|ui| {
            heading(ui, pal, "Modules");
            ui.add_space(8.0);
            let (word, color) = if m.trouble {
                ("Couldn't save your settings", pal.status_err)
            } else {
                match m.link {
                    Link::Live => ("Live in your game", pal.status_ok),
                    Link::Deaf => ("Applies when you close the game", pal.status_warn),
                    Link::Off => ("Saved for your next game", pal.ink_soft),
                }
            };
            pill(ui, pal, word, pal.paper_light, color);
            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                let edit = egui::TextEdit::singleline(&mut page.search).hint_text(t("Search modules...")).font(body(14.0)).margin(egui::Margin::symmetric(12, 7)).desired_width(190.0);
                if ui.add(edit).changed() {
                    page.since = Instant::now();
                }
            });
        });
        ui.add_space(8.0);

        // ---- kinds of modules
        let needle = page.search.trim().to_lowercase();
        ui.horizontal_wrapped(|ui| {
            ui.spacing_mut().item_spacing = Vec2::new(6.0, 6.0);
            for (i, name) in CATEGORIES.iter().enumerate() {
                let on = m.list.iter().filter(|x| x.category == i && m.is_on(&x.name)).count();
                let word = if on > 0 { format!("{}  {on}", t(name)) } else { t(name).to_owned() };
                if theme::chip(ui, pal, &word, page.category == i && needle.is_empty()).clicked() {
                    page.category = i;
                    page.search.clear();
                    page.since = Instant::now();
                }
            }
        });
        ui.add_space(8.0);

        let needle = page.search.trim().to_lowercase();
        let shown: Vec<usize> = (0..m.list.len())
            .filter(|&i| {
                let x = &m.list[i];
                if needle.is_empty() { x.category == page.category } else { x.name.to_lowercase().contains(&needle) || x.tip.to_lowercase().contains(&needle) }
            })
            .collect();
        page.nothing_found = shown.is_empty();
        if let Some(&first) = shown.first().filter(|_| !shown.contains(&page.chosen)) {
            page.chosen = first;
            page.listening = false;
        }
        let area = ui.available_rect_before_wrap();
        if shown.is_empty() {
            ui.painter().text(Pos2::new(area.center().x, area.top() + 26.0), Align2::CENTER_CENTER, tf("Nothing called \"{}\"", &[&page.search.trim()]), bold(16.0), pal.ink);
            self.modules_page.modules = Some(m);
            let room = Rect::from_min_max(Pos2::new(area.left(), area.top() + 56.0), area.max);
            self.render_pose(ui, pal, "search", "look", room);
            return;
        }

        // ---- the list
        let left = Rect::from_min_max(area.min, Pos2::new(area.left() + area.width() * 0.5 - 8.0, area.bottom()));
        let right = Rect::from_min_max(Pos2::new(left.right() + 16.0, area.top()), area.max);
        let mut list = ui.new_child(UiBuilder::new().max_rect(left));
        let gone = page.since.elapsed().as_secs_f32();
        ScrollArea::vertical().id_salt(("modules", page.category, needle.is_empty())).auto_shrink([false, false]).show(&mut list, |ui| {
            ui.spacing_mut().item_spacing.y = 6.0;
            for (n, &i) in shown.iter().enumerate() {
                let (r, resp) = ui.allocate_exact_size(Vec2::new(ui.available_width() - 8.0, 50.0), Sense::click());
                if page.scroll_to && page.chosen == i {
                    ui.scroll_to_rect(r, Some(egui::Align::Center));
                    page.scroll_to = false;
                }
                if !ui.is_rect_visible(r) {
                    continue;
                }
                let come = if animate { ((gone - n.min(14) as f32 * 0.022) / 0.22).clamp(0.0, 1.0) } else { 1.0 };
                let come = 1.0 - (1.0 - come).powi(3);
                if come < 1.0 {
                    ctx.request_repaint();
                }
                let name = m.list[i].name.clone();
                let mut on = m.is_on(&name);
                let mine = page.chosen == i;
                let hover = ctx.animate_bool_with_time(resp.id, resp.hovered(), 0.1);
                let lit = ctx.animate_bool_with_time(resp.id.with("on"), on, 0.16);
                let chosen = ctx.animate_bool_with_time(resp.id.with("mine"), mine, 0.14);
                let r = r.translate(Vec2::new((1.0 - come) * 34.0 + chosen * 3.0 + hover * 2.0, 0.0));
                let mut row = ui.new_child(UiBuilder::new().max_rect(r));
                row.multiply_opacity(come);
                let p = row.painter().clone();
                let cr = pal.cr(12.0);
                p.rect(r, cr, pal.paper_light.lerp_to_gamma(pal.paper_deep, hover * 0.6), Stroke::new(pal.line + chosen * 1.2, pal.ink), StrokeKind::Inside);
                // a coloured edge while it is on
                if lit > 0.0 {
                    let edge = Rect::from_min_size(r.min + Vec2::new(7.0, 11.0), Vec2::new(5.0, (r.height() - 22.0) * lit));
                    p.rect_filled(edge, CornerRadius::same(3), pal.accent);
                }
                let key = m.key(&name);
                let mut x = r.right() - 12.0;
                let spot = Rect::from_min_max(Pos2::new(x - 44.0, r.center().y - 12.0), Pos2::new(x, r.center().y + 12.0));
                if name != "ClickGui" {
                    let mut knob = row.new_child(UiBuilder::new().max_rect(spot).id_salt("switch"));
                    if theme::toggle(&mut knob, pal, &mut on) {
                        m.set_on(&name, on);
                    }
                }
                x -= 54.0;
                if key != 0 {
                    let word = key_name(key);
                    let g = p.layout_no_wrap(word.clone(), bold(11.5), pal.ink);
                    let b = Rect::from_min_max(Pos2::new(x - g.size().x - 14.0, r.center().y - 11.0), Pos2::new(x, r.center().y + 11.0));
                    p.rect(b, pal.cr(6.0), pal.paper_deep, Stroke::new(1.4_f32, pal.ink), StrokeKind::Inside);
                    p.text(b.center(), Align2::CENTER_CENTER, word, bold(11.5), pal.ink);
                    x = b.left() - 8.0;
                }
                let text = Rect::from_min_max(Pos2::new(r.left() + 20.0, r.top()), Pos2::new(x, r.bottom()));
                let mut words = row.new_child(UiBuilder::new().max_rect(text.shrink2(Vec2::new(0.0, 6.0))));
                words.spacing_mut().item_spacing.y = 0.0;
                words.add(Label::new(RichText::new(&name).font(bold(15.0)).color(pal.ink)).truncate().selectable(false));
                words.add(Label::new(RichText::new(&m.list[i].tip).font(body(12.0)).color(pal.ink_soft)).truncate().selectable(false));
                if resp.on_hover_cursor(egui::CursorIcon::PointingHand).clicked() {
                    page.chosen = i;
                    page.listening = false;
                }
            }
            ui.add_space(6.0);
        });

        // ---- the chosen one
        let chosen = page.chosen;
        let name = m.list[chosen].name.clone();
        card(ui.painter(), pal, right, pal.paper_light);
        let mut side = ui.new_child(UiBuilder::new().max_rect(right.shrink2(Vec2::new(18.0, 14.0))).id_salt(("chosen", chosen)));
        let ui = &mut side;
        let fresh = ctx.animate_value_with_time(egui::Id::new("chosen_page"), chosen as f32, if animate { 0.18 } else { 0.0 });
        ui.multiply_opacity((1.0 - (fresh - chosen as f32).abs()).clamp(0.25, 1.0));
        ui.spacing_mut().item_spacing.y = 4.0;
        ui.horizontal(|ui| {
            ui.label(RichText::new(&name).font(black(22.0)).color(pal.ink));
            if name != "ClickGui" {
                ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| {
                    let mut on = m.is_on(&name);
                    if theme::toggle(ui, pal, &mut on) {
                        m.set_on(&name, on);
                    }
                });
            }
        });
        ui.add(Label::new(RichText::new(&m.list[chosen].tip).font(body(13.5)).color(pal.ink_soft)).wrap());
        ui.add_space(4.0);
        ui.horizontal(|ui| {
            ui.label(RichText::new(t("Key")).font(bold(14.0)).color(pal.ink));
            let word = if page.listening {
                t("Press a key...").to_owned()
            } else if m.key(&name) == 0 {
                t("None").to_owned()
            } else {
                key_name(m.key(&name))
            };
            if theme::chip(ui, pal, &word, page.listening).clicked() {
                page.listening = !page.listening;
            }
            if page.listening {
                ui.label(RichText::new(t("Esc cancels, Backspace clears")).font(body(12.0)).color(pal.ink_soft));
            }
        });
        if page.listening {
            let pressed = ctx.input(|i| i.events.iter().find_map(|e| if let egui::Event::Key { key, pressed: true, .. } = e { Some(*key) } else { None }));
            match pressed {
                Some(egui::Key::Escape) => page.listening = false,
                Some(egui::Key::Backspace | egui::Key::Delete) => {
                    m.set_key(&name, 0);
                    page.listening = false;
                }
                Some(k) => {
                    if let Some(v) = windows_key(k) {
                        m.set_key(&name, v);
                        page.listening = false;
                    }
                }
                None => {}
            }
        }
        ui.add_space(6.0);
        ui.painter().hline(ui.max_rect().x_range(), ui.cursor().top(), Stroke::new(1.5_f32, pal.paper_deep));
        ui.add_space(8.0);
        let mut change: Option<(String, Value)> = None;
        let mut reset = false;
        let room = ui.available_height() - 40.0;
        ScrollArea::vertical().id_salt(("settings", chosen)).max_height(room).auto_shrink([false, false]).show(ui, |ui| {
            ui.spacing_mut().item_spacing.y = 9.0;
            let wide = ui.available_width() - 12.0;
            for s in &m.list[chosen].settings {
                let now = m.value(&name, s);
                let new = match &s.kind {
                    Kind::Bool { default } => {
                        let mut on = now.as_bool().unwrap_or(*default);
                        let mut hit = false;
                        ui.horizontal(|ui| {
                            ui.set_width(wide);
                            let text = ui.add(Label::new(RichText::new(&s.name).font(bold(14.0)).color(pal.ink)).selectable(false));
                            if !s.tip.is_empty() {
                                text.on_hover_text(&s.tip);
                            }
                            ui.with_layout(egui::Layout::right_to_left(egui::Align::Center), |ui| hit = theme::toggle(ui, pal, &mut on));
                        });
                        hit.then(|| on.into())
                    }
                    Kind::Int { default, min, max } => {
                        let v = now.as_f64().unwrap_or(*default as f64);
                        theme::slider(ui, pal, wide, &s.name, &s.tip, v, *min as f64, *max as f64, true).map(|v| (v.round() as i64).into())
                    }
                    Kind::Float { default, min, max } => {
                        let v = now.as_f64().unwrap_or(*default);
                        theme::slider(ui, pal, wide, &s.name, &s.tip, v, *min, *max, false).map(Value::from)
                    }
                    Kind::Choice { default, choices } => {
                        let v = now.as_i64().unwrap_or(*default);
                        let mut new = None;
                        let text = ui.add(Label::new(RichText::new(&s.name).font(bold(14.0)).color(pal.ink)).selectable(false));
                        if !s.tip.is_empty() {
                            text.on_hover_text(&s.tip);
                        }
                        ui.horizontal_wrapped(|ui| {
                            ui.set_width(wide);
                            ui.spacing_mut().item_spacing = Vec2::new(6.0, 6.0);
                            for (k, c) in choices.iter().enumerate() {
                                if theme::chip(ui, pal, c, v == k as i64).clicked() && v != k as i64 {
                                    new = Some((k as i64).into());
                                }
                            }
                        });
                        new
                    }
                };
                if let Some(v) = new {
                    change = Some((s.name.clone(), v));
                }
            }
            ui.add_space(4.0);
        });
        ui.add_space(6.0);
        if button(ui, pal, "Reset settings", true).clicked() {
            reset = true;
        }
        if let Some((key, value)) = change {
            m.set(&name, &key, value);
        }
        if reset {
            m.reset(chosen);
        }
        self.modules_page.modules = Some(m);
    }
}
