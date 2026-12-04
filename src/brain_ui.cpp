#include "brain_ui.hpp"
//idk why clangd hates this but it does
//i mean liblvgl is in fact used here so it is needed but clangd is just being dumb and wants it removed for some reason???
#include "liblvgl/lvgl.h" //clngd thinks this is unused but it is actually used?? wtf clangd why are you like this
#include <cmath>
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
lv_obj_t* debugButton = nullptr;
lv_obj_t* debugButtonLabel = nullptr;
lv_obj_t* debugPanel = nullptr;
lv_obj_t* debugDataLabel = nullptr;
bool debugVisible = false;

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

void formatTenths(char* buffer, std::size_t bufferSize, double value) {
	if (!std::isfinite(value) || value < -1000000.0 || value > 1000000.0) {
		std::snprintf(buffer, bufferSize, "ERR");
		return;
	}

	const int tenths = static_cast<int>(value * 10.0);
	const int magnitude = tenths < 0 ? -tenths : tenths;
	std::snprintf(buffer, bufferSize, "%s%d.%d",
		tenths < 0 ? "-" : "", magnitude / 10, magnitude % 10);
}

void renderDebugData(const DebugData& data) {
	char x[20];
	char y[20];
	char theta[20];
	char imuHeading[20];
	char verticalRotation[20];
	char horizontalRotation[20];
	char text[160];

	formatTenths(x, sizeof(x), data.xInches);
	formatTenths(y, sizeof(y), data.yInches);
	formatTenths(theta, sizeof(theta), data.thetaDegrees);
	formatTenths(imuHeading, sizeof(imuHeading), data.imuHeadingDegrees);
	formatTenths(verticalRotation, sizeof(verticalRotation),
		data.verticalRotationCentidegrees / 100.0);
	formatTenths(horizontalRotation, sizeof(horizontalRotation),
		data.horizontalRotationCentidegrees / 100.0);
	const char* imuValue = data.imuCalibrating ? "CALIBRATING" : imuHeading;
	const char* imuUnits = data.imuCalibrating ? "" : " deg";
	std::snprintf(text, sizeof(text),
		"X: %s  Y: %s in\nTheta: %s deg\nIMU: %s%s\nVert: %s deg\nHoriz: %s deg",
		x, y, theta, imuValue, imuUnits, verticalRotation, horizontalRotation);
	lv_label_set_text(debugDataLabel, text);
}

void updateDebugTimer(lv_timer_t*) {
	if (!debugVisible || uiActions.getDebugData == nullptr) return;
	renderDebugData(uiActions.getDebugData());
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

void onDebugPressed(lv_event_t*) {
	debugVisible = !debugVisible;
	if (debugVisible) {
		lv_obj_remove_flag(debugPanel, LV_OBJ_FLAG_HIDDEN);
		lv_label_set_text(debugButtonLabel, "CLOSE");
		renderDebugData(uiActions.getDebugData());
	} else {
		lv_obj_add_flag(debugPanel, LV_OBJ_FLAG_HIDDEN);
		lv_label_set_text(debugButtonLabel, "DBG");
	}
}

}  // namespace

void initialize(Actions actions) {
	uiActions = actions;
	lv_lock();
	root = lv_obj_create(nullptr);
	lv_screen_load(root);
	const int screenWidth = lv_obj_get_width(root);
	const int screenHeight = lv_obj_get_height(root);
	const int margin = 10;
	const int buttonGap = 8;
	const int buttonWidth = (screenWidth - margin * 2 - buttonGap * 2) / 3;
	const int buttonHeight = 68;
	const int buttonY = screenHeight - buttonHeight - margin;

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
	lv_obj_set_width(positionLabel, screenWidth - margin * 2 - 76);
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

	const int debugPanelWidth = 190;
	const int debugPanelHeight = 120;
	debugPanel = lv_obj_create(root);
	lv_obj_set_pos(debugPanel, screenWidth - debugPanelWidth - margin, 40);
	lv_obj_set_size(debugPanel, debugPanelWidth, debugPanelHeight);
	lv_obj_set_style_bg_color(debugPanel, lv_color_hex(0x1E293B), LV_PART_MAIN);
	lv_obj_set_style_bg_opa(debugPanel, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_border_color(debugPanel, lv_color_hex(0x64748B), LV_PART_MAIN);
	lv_obj_set_style_border_width(debugPanel, 1, LV_PART_MAIN);
	lv_obj_set_style_radius(debugPanel, 8, LV_PART_MAIN);
	lv_obj_set_style_pad_all(debugPanel, 6, LV_PART_MAIN);
	lv_obj_remove_flag(debugPanel, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_add_flag(debugPanel, LV_OBJ_FLAG_HIDDEN);

	lv_obj_t* debugTitle = createLabel(debugPanel, 4, 2, debugPanelWidth - 16, 20,
		&lv_font_montserrat_16, lv_color_hex(0x93C5FD));
	lv_label_set_text(debugTitle, "ODOM / SENSORS");
	lv_obj_set_style_text_align(debugTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
	debugDataLabel = createLabel(debugPanel, 4, 24, debugPanelWidth - 16, 86,
		&lv_font_montserrat_14, lv_color_hex(0xFFFFFF));
	lv_obj_set_style_text_align(debugDataLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);

	debugButton = createButton(root, screenWidth - 70, 5, 60, 32,
		"DBG", lv_color_hex(0x475569), &debugButtonLabel);
	lv_obj_add_event_cb(debugButton, onDebugPressed, LV_EVENT_CLICKED, nullptr);
	lv_obj_add_event_cb(nextButton, onNextAutonPressed, LV_EVENT_CLICKED, nullptr);
	lv_obj_add_event_cb(confirmButton, onConfirmAutonPressed, LV_EVENT_CLICKED, nullptr);
	lv_obj_add_event_cb(allianceButton, onAlliancePressed, LV_EVENT_CLICKED, nullptr);
	renderSelection(uiActions.getSelection());
	if (lv_timer_create(updateDebugTimer, 250, nullptr) == nullptr) {
		std::printf("Failed to create brain UI debug refresh timer\n");
	}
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
