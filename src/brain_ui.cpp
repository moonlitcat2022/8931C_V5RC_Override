#include "brain_ui.hpp"
//idk why clangd hates this but it does
//i mean liblvgl is in fact used here so it is needed but clangd is just being dumb and wants it removed for some reason???
#include "liblvgl/lvgl.h"
#include <cstdio>

namespace brain_ui {
namespace {

Actions uiActions{};
lv_obj_t* root = nullptr;
lv_obj_t* positionLabel = nullptr;
lv_obj_t* nameLabel = nullptr;
lv_obj_t* statusLabel = nullptr;
lv_obj_t* nextButton = nullptr;
lv_obj_t* confirmButton = nullptr;
lv_obj_t* allianceButton = nullptr;
lv_obj_t* nextButtonLabel = nullptr;
lv_obj_t* confirmButtonLabel = nullptr;
lv_obj_t* allianceButtonLabel = nullptr;

void setLabelStyle(lv_obj_t* label, const lv_font_t* font, lv_color_t color) {
	lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
	lv_obj_set_style_text_color(label, color, LV_PART_MAIN);
	lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
}

lv_obj_t* createLabel(lv_obj_t* parent, int x, int y, int width, int height,
	const lv_font_t* font, lv_color_t color) {
	lv_obj_t* label = lv_label_create(parent);
	lv_obj_set_pos(label, x, y);
	lv_obj_set_size(label, width, height);
	setLabelStyle(label, font, color);
	return label;
}

lv_obj_t* createButton(lv_obj_t* parent, int x, int y, int width, int height,
	const char* text, lv_color_t color, lv_obj_t** buttonLabel) {
	lv_obj_t* button = lv_button_create(parent);
	lv_obj_set_pos(button, x, y);
	lv_obj_set_size(button, width, height);
	lv_obj_set_style_bg_color(button, color, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(button, LV_OPA_COVER, LV_PART_MAIN);
	const lv_style_selector_t pressedSelector =
		static_cast<lv_style_selector_t>(LV_PART_MAIN) | static_cast<lv_style_selector_t>(LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(button, lv_color_hex(0x334155), pressedSelector);
	lv_obj_set_style_border_width(button, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(button, 12, LV_PART_MAIN);

	*buttonLabel = lv_label_create(button);
	lv_label_set_text(*buttonLabel, text);
	lv_obj_center(*buttonLabel);
	setLabelStyle(*buttonLabel, &lv_font_montserrat_20, lv_color_hex(0xFFFFFF));
	return button;
}

void renderSelection(const AutonSelection& selection) {
	if (root == nullptr) return;

	char position[24];
	char status[40];
	std::snprintf(position, sizeof(position), "AUTON %d / %d", selection.index + 1, selection.count);
	std::snprintf(status, sizeof(status), "%s | %s",
		selection.confirmed ? "CONFIRMED" : "NOT CONFIRMED",
		selection.redAlliance ? "RED" : "BLUE");

	lv_label_set_text(positionLabel, position);
	lv_label_set_text(nameLabel, selection.name);
	lv_label_set_text(statusLabel, status);
	lv_label_set_text(nextButtonLabel, "NEXT\nROUTINE");
	lv_label_set_text(confirmButtonLabel, selection.confirmed ? "UNDO\nCONFIRM" : "CONFIRM\nAUTON");
	lv_label_set_text(allianceButtonLabel,
		selection.redAlliance ? "SWITCH TO\nBLUE" : "SWITCH TO\nRED");
	lv_obj_remove_flag(nextButton, LV_OBJ_FLAG_HIDDEN);
	lv_obj_remove_flag(confirmButton, LV_OBJ_FLAG_HIDDEN);
	lv_obj_remove_flag(allianceButton, LV_OBJ_FLAG_HIDDEN);
}

void onNextAutonPressed(lv_event_t*) {
	uiActions.nextAuton();
	renderSelection(uiActions.getSelection());
}

void onConfirmAutonPressed(lv_event_t*) {
	uiActions.toggleConfirmation();
	renderSelection(uiActions.getSelection());
}

void onAlliancePressed(lv_event_t*) {
	uiActions.toggleAlliance();
	renderSelection(uiActions.getSelection());
}

}  // namespace

void initialize(Actions actions) {
	uiActions = actions;
	lv_lock();
	lv_obj_t* screen = lv_screen_active();
	const int screenWidth = lv_display_get_horizontal_resolution(lv_display_get_default());
	const int screenHeight = lv_display_get_vertical_resolution(lv_display_get_default());
	const int margin = 10;
	const int buttonGap = 8;
	const int buttonWidth = (screenWidth - margin * 2 - buttonGap * 2) / 3;
	const int buttonHeight = 68;
	const int buttonY = screenHeight - buttonHeight - margin;

	root = lv_obj_create(screen);
	lv_obj_set_pos(root, 0, 0);
	lv_obj_set_size(root, screenWidth, screenHeight);
	lv_obj_remove_style_all(root);
	lv_obj_set_style_bg_color(root, lv_color_hex(0x101827), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_width(root, 0, LV_PART_MAIN);
	lv_obj_set_style_pad_all(root, 0, LV_PART_MAIN);
	lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);

	positionLabel = createLabel(root, margin, 6, screenWidth - margin * 2, 30,
		&lv_font_montserrat_24, lv_color_hex(0xCBD5E1));
	nameLabel = createLabel(root, margin, 38, screenWidth - margin * 2, 46,
		&lv_font_montserrat_36, lv_color_hex(0xFFFFFF));
	statusLabel = createLabel(root, margin, 86, screenWidth - margin * 2, 32,
		&lv_font_montserrat_20, lv_color_hex(0xA7F3D0));

	nextButton = createButton(root, margin, buttonY, buttonWidth, buttonHeight,
		"NEXT\nROUTINE", lv_color_hex(0x2563EB), &nextButtonLabel);
	confirmButton = createButton(root, margin + buttonWidth + buttonGap, buttonY,
		buttonWidth, buttonHeight, "CONFIRM\nAUTON", lv_color_hex(0x059669), &confirmButtonLabel);
	allianceButton = createButton(root, margin + (buttonWidth + buttonGap) * 2, buttonY,
		buttonWidth, buttonHeight, "SWITCH TO\nBLUE", lv_color_hex(0x7C3AED), &allianceButtonLabel);

	lv_obj_add_event_cb(nextButton, onNextAutonPressed, LV_EVENT_CLICKED, nullptr);
	lv_obj_add_event_cb(confirmButton, onConfirmAutonPressed, LV_EVENT_CLICKED, nullptr);
	lv_obj_add_event_cb(allianceButton, onAlliancePressed, LV_EVENT_CLICKED, nullptr);
	renderSelection(uiActions.getSelection());
	lv_unlock();
}

void showSelection(const AutonSelection& selection) {
	if (root == nullptr) return;
	lv_lock();
	renderSelection(selection);
	lv_unlock();
}

void showStatus(const char* heading, const char* title, const char* details) {
	if (root == nullptr) return;
	lv_lock();
	lv_label_set_text(positionLabel, heading);
	lv_label_set_text(nameLabel, title);
	lv_label_set_text(statusLabel, details);
	lv_obj_add_flag(nextButton, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(confirmButton, LV_OBJ_FLAG_HIDDEN);
	lv_obj_add_flag(allianceButton, LV_OBJ_FLAG_HIDDEN);
	lv_unlock();
}

}  // namespace brain_ui
