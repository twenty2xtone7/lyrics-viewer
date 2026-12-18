//! The widgets the lyrics panel and its line menu call.
//!
//! `context_popup`, `menu_body`, `widest_id`, `menu_divider`, `menu_action`,
//! `menu_choice`, `menu_row` and `icon_at` are copied from `src/ui/widgets.rs`;
//! `menu_row` loses only its song-rating gesture (the ratings subsystem), and
//! `icon_at` its per-theme vector-icon branch. The rest of that module — cards,
//! rows, covers, search, toasts, dialogs — belongs to other pages.

use egui::{Align2, Color32, Pos2, Response, Sense, Ui, vec2, pos2};

use crate::theme;
use crate::theme::icon;

pub fn named(resp: Response, name: &str) -> Response {
    resp.widget_info(|| egui::WidgetInfo::labeled(egui::Role::Button, true, name));
    resp
}

pub fn context_popup<'a>(resp: &Response) -> egui::Popup<'a> {
    popup_extras(&resp.ctx, egui::Popup::default_response_id(resp));
    egui::Popup::context_menu(resp).frame(theme::menu_frame(&resp.ctx.global_style()))
}

pub fn menu_body(ui: &mut Ui, width: f32) {
    // A menu's first frame is egui's invisible sizing pass: there the rows widen the menu
    // themselves, so it is placed at its full width before it shows. After that, it takes
    // the widest the rows asked for in the frame before.
    let widest = if ui.is_sizing_pass() { 0.0 } else { ui.ctx().data(|d| d.get_temp::<(u64, f32)>(widest_id(ui))).map_or(0.0, |(_, w)| w) };
    ui.set_width(width.max(widest));
    ui.spacing_mut().item_spacing = vec2(0.0, 2.0);
}

fn widest_id(ui: &Ui) -> egui::Id {
    ui.layer_id().id.with("menu-widest")
}

/// A thin line between groups of menu rows.
pub fn menu_divider(ui: &mut Ui) {
    ui.add_space(5.0);
    let (r, _) = ui.allocate_exact_size(vec2(ui.available_width(), 1.0), Sense::hover());
    ui.painter().rect_filled(r.shrink2(vec2(8.0, 0.0)), 0.0, theme::glass_panel(0.08));
    ui.add_space(5.0);
}

pub fn menu_action(ui: &mut Ui, glyph: Option<char>, label: &str) -> bool {
    menu_row(ui, glyph, label, true)
}

/// A menu row for one of several choices (a Sort menu's orders), ticked when it's the one
/// on. Looks like [`menu_action`]'s rows, the tick where their icons go.
pub fn menu_choice(ui: &mut Ui, label: &str, on: bool) -> bool {
    menu_row(ui, on.then_some(icon::CHECK), label, false)
}

fn menu_row(ui: &mut Ui, glyph: Option<char>, label: &str, arrow: bool) -> bool {
    let m = crate::preset::active().app.menu_look;
    let text = ui.painter().layout_no_wrap(label.to_owned(), theme::regular(14.0), theme::text());
    // The label after its icon (or before it, on the right), with room at the end, and as
    // far as the slides below move it: what the menu must be wide enough for.
    let need = text.size().x + if m.icon_right { 52.0 } else { 56.0 } + m.item_slide.max(0.0) + m.row_slide.max(0.0);
    let (id, pass) = (widest_id(ui), ui.ctx().cumulative_pass_nr());
    ui.ctx().data_mut(|d| {
        let widest = d.get_temp_mut_or_default::<(u64, f32)>(id);
        *widest = (pass, if widest.0 == pass { widest.1.max(need) } else { need });
    });
    let (rect, response) = ui.allocate_exact_size(vec2(ui.available_width().max(need), m.row_px.max(26.0)), Sense::click());
    let response = named(response, label).on_hover_cursor(egui::CursorIcon::PointingHand);
    if response.hovered() {
        ui.painter().rect_filled(rect, theme::menu_row_radius(), theme::glass(m.hover));
    }
    if m.separator > 0.0 {
        ui.painter().hline(rect.x_range(), rect.bottom() + ui.spacing().item_spacing.y / 2.0, egui::Stroke::new(1.0, theme::glass(m.separator)));
    }
    let color = if response.hovered() { theme::text() } else { theme::text_dim() };
    // Rows slide in as the menu opens.
    let slide = if m.item_slide > 0.0 && !theme::anim_off() {
        let since = ui.ctx().input(|i| i.time) - ui.ctx().data(|d| d.get_temp::<f64>(egui::Id::unique("menu-opened"))).unwrap_or(0.0);
        m.item_slide * (1.0 - theme::ease_out(since as f32 / theme::secs(0.2) as f32))
    } else {
        0.0
    };
    let slide = slide + if m.row_slide > 0.0 { m.row_slide * theme::anim_bool(ui.ctx(), response.id.with("slide"), response.hovered(), 0.12) } else { 0.0 };
    let (icon_x, text_x) = if m.icon_right { (rect.right() - 19.0 + slide, rect.left() + 12.0 + slide) } else { (rect.left() + 19.0 + slide, rect.left() + 40.0 + slide) };
    if let Some(glyph) = glyph {
        icon_at(ui, pos2(icon_x, rect.center().y), glyph, 16.0, color);
    } else if arrow {
        ui.painter().text(pos2(icon_x, rect.center().y), Align2::CENTER_CENTER, "↗", theme::semibold(17.0), color);
    }
    ui.painter().galley(pos2(text_x, rect.center().y - text.size().y / 2.0), text, theme::text());
    let activate = response.clicked();
    if activate { ui.close(); }
    activate
}

pub fn icon_at(ui: &Ui, center: Pos2, glyph: char, size: f32, color: Color32) {
    // Centred on the drawn shape: egui places these glyphs flush left in their box
    // (dropping the font's side bearing) and a little high, so box-centring is off.
    let g = ui.painter().layout_no_wrap(glyph.to_string(), theme::icon_font(size), color);
    let ink = g.mesh_bounds;
    let pos = if ink.is_positive() { center - ink.center().to_vec2() } else { center - g.size() / 2.0 };
    // Play is a triangle: centred on its box, its weight sits left. Centre its centroid.
    let pos = if glyph == theme::icon::PLAY { pos + vec2(0.083 * size, 0.0) } else { pos };
    ui.painter().galley(pos, g, color);
}

fn popup_extras(ctx: &egui::Context, id: egui::Id) {
    let open = egui::Popup::is_id_open(ctx, id);
    let opened = id.with("opened");
    if !open {
        ctx.data_mut(|d| d.remove::<f64>(opened));
        return;
    }
    let look = &crate::preset::active().app;
    let now = ctx.input(|i| i.time);
    let since = ctx.data_mut(|d| *d.get_temp_mut_or_insert_with(opened, || now));
    ctx.data_mut(|d| d.insert_temp(egui::Id::unique("menu-opened"), since));
    // Off: the menu is open at full size from its first frame.
    let since = if theme::anim_off() { f64::NEG_INFINITY } else { since };
    if look.menu_look.item_slide > 0.0 && now - since < theme::secs(0.2) {
        ctx.request_repaint();
    }
    let scale = match look.menu_look.pop {
        Some([from, secs]) => {
            let t = ((now - since) as f32 / theme::secs(f64::from(secs.max(0.01))) as f32).clamp(0.0, 1.0);
            if t < 1.0 {
                ctx.request_repaint();
            }
            egui::lerp(from..=1.0, theme::ease_out(t))
        }
        None => 1.0,
    };
    let Some(rect) = ctx.memory(|m| m.area_rect(id)) else { return };
    // Set every frame, so the zoom's last frame leaves the menu at full size.
    let c = rect.center().to_vec2();
    let layer = egui::LayerId::new(egui::Order::Foreground, id);
    ctx.set_transform_layer(layer, egui::emath::TSTransform::from_translation(c) * egui::emath::TSTransform::from_scaling(scale) * egui::emath::TSTransform::from_translation(-c));
    if let Some(glass) = look.glass.menu {
        // In the menu's own layer, before its frame, so it frosts all that's under the menu
        // and zooms with it. A layer of its own fell under Settings' sheet once the menu had
        // been closed, and the sheet's rows showed sharp through the menu (#727).
        let radius = ctx.global_style().visuals.menu_corner_radius.nw as f32;
        crate::shader::frost(&ctx.layer_painter(layer), rect, crate::shader::Frost { look: glass, radius, opacity: 1.0, fade: 0.0 });
    }
}