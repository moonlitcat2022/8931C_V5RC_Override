#ifndef BRAIN_UI_HPP
#define BRAIN_UI_HPP

#include <cstdint>

namespace brain_ui {

struct AutonSelection {
	int index;
	int count;
	const char* name;
	bool confirmed;
	bool redAlliance;
};

struct DebugData {
	float xInches;
	float yInches;
	float thetaDegrees;
	double imuHeadingDegrees;
	bool imuCalibrating;
	std::int32_t verticalRotationCentidegrees;
	std::int32_t horizontalRotationCentidegrees;
};

struct Actions {
	void (*nextAuton)();
	void (*toggleConfirmation)();
	void (*toggleAlliance)();
	AutonSelection (*getSelection)();
	DebugData (*getDebugData)();
};

void initialize(Actions actions);
void showSelection(const AutonSelection& selection);
void showStatus(const char* heading, const char* title, const char* details);

}  // namespace brain_ui

#endif  // BRAIN_UI_HPP
