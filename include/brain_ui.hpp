#ifndef BRAIN_UI_HPP
#define BRAIN_UI_HPP

namespace brain_ui {

struct AutonSelection {
	int index;
	int count;
	const char* name;
	bool confirmed;
	bool redAlliance;
};

struct Actions {
	void (*nextAuton)();
	void (*toggleConfirmation)();
	void (*toggleAlliance)();
	AutonSelection (*getSelection)();
};

void initialize(Actions actions);
void showSelection(const AutonSelection& selection);
void showStatus(const char* heading, const char* title, const char* details);

}  // namespace brain_ui

#endif  // BRAIN_UI_HPP
