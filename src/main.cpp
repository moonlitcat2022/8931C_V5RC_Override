// IMPORTANT THINGS TO REMEMBER:
// 1. Always include a delay ("pros::delay(20);" or similar) in loops as to not exhaust brain resources!
#include "main.h"
#include "lemlib/api.hpp" // IWYU pragma: keep
#include "lemlib/chassis/chassis.hpp"
#include "liblvgl/llemu.h"
#include "pros/misc.hpp"
#include "pros/motors.hpp"
#include "pros/rotation.hpp"
#include <cstdint>
#include <cstdio>

// Master controller used by the driver-control loop.
pros::Controller controller(pros::E_CONTROLLER_MASTER);

// Drive motors, negative port reverses a motor.
pros::MotorGroup right_mg({9, 1}, pros::v5::MotorGears::green);
pros::MotorGroup left_mg({-20, -12}, pros::v5::MotorGears::green);

// Green-cartridge motor for the toggle and lift.
//the naming here is quite confusing and will be fixed soonish
pros::Motor armMotor(8, pros::v5::MotorGears::blue, pros::v5::MotorUnits::rotations);
pros::Motor clawMotor(15, pros::v5::MotorGears::blue, pros::v5::MotorUnits::rotations);

//LEDs
pros::adi::DigitalOut greenLEDH('H');
pros::adi::DigitalOut redLEDG('G');
pros::adi::DigitalOut greenLEDF('F');
pros::adi::DigitalOut redLEDE('E');
pros::adi::DigitalOut redLEDC('C');

// Calibrate this as toggle-motor rotations per inch of lift travel.
double armMotorRotationsPerInch = 1.0;
// Set this to the lift's consistent physical height when the robot initializes.
double armBaselineHeightInches = 0.0;
bool armBaselineCaptured = false;

// Move the arm by a relative distance in inches; positive inches follow the motor's positive direction.
std::int32_t moveArmInches(double inches, std::int32_t velocity = 100) {
	return armMotor.move_relative(inches * armMotorRotationsPerInch, velocity);
}

// Move to an absolute height using the startup height as the encoder's zero reference.
std::int32_t moveArmToHeight(double heightInches, std::int32_t velocity = 100) {
	if (!armBaselineCaptured) return PROS_ERR;
	const double targetRotations =
		(heightInches - armBaselineHeightInches) * armMotorRotationsPerInch;
	return armMotor.move_absolute(targetRotations, velocity);
}

// imu
pros::Imu imu(2);

// rotation sensors for odometry
pros::Rotation verticalRotationSensor(13);
pros::Rotation horizontalRotationSensor(19);

// Tracking wheel diameter and offsets 
constexpr float trackingWheelDiameter = 2.125;
constexpr float verticalTrackingOffset = 2.5;   // inches from centre; negative left, positive right
constexpr float horizontalTrackingOffset = 6.00; // inches from centre; negative back, positive front

// The vertical wheel measures forward/backward travel; the horizontal wheel measures sideways travel.
lemlib::TrackingWheel verticalTrackingWheel(&verticalRotationSensor, trackingWheelDiameter,
	verticalTrackingOffset);
lemlib::TrackingWheel horizontalTrackingWheel(&horizontalRotationSensor, trackingWheelDiameter,
	horizontalTrackingOffset);

// LemLib drivetrain model, rpm is NOT motor cartrige but is physical wheel rpm after gearing
lemlib::Drivetrain drive(
	&left_mg,
	&right_mg,
	13.625,  // track width (in)
	3.25,    // wheel diameter (in)
	120,     // wheel RPM (200 RPM green cartridge * 3/5 reduction)
	8.0      // horizontal drift
);

// Linear motion controller settings
lemlib::ControllerSettings linearSettings(
	28.0,   // kP
	0.0,    // kI
	3.0,    // kD
	3.0,    // antiWindup
	1.0,    // smallError (in)
	100.0,  // smallErrorTimeout (ms)
	3.0,    // largeError (in)
	500.0,  // largeErrorTimeout (ms)
	15.0    // slew
);

// Turning controller settings dont confuse with linear
lemlib::ControllerSettings angularSettings(
	10.0,
	0.0,
	3.0,
	3.0,
	1.0,
	100.0,
	3.0,
	500.0,
	5.0
);

// Fallback motor-encoder tracking wheels if neede for some reason
// lemlib::TrackingWheel leftDriveEncoder(&left_mg, drive.wheelDiameter, -drive.trackWidth / 2, drive.rpm);
// lemlib::TrackingWheel rightDriveEncoder(&right_mg, drive.wheelDiameter, drive.trackWidth / 2, drive.rpm);

// Swap to (&leftDriveEncoder, nullptr, &rightDriveEncoder, nullptr, &imu) if odom wheels are dysfunctional
lemlib::OdomSensors sensors(&verticalTrackingWheel, nullptr, &horizontalTrackingWheel, nullptr, &imu);

// Chassis combines the drive model, motion controllers, and odometry sensors (tells lemlib that theres actually a robot to control)
lemlib::Chassis chassis(drive, linearSettings, angularSettings, sensors);

enum class AllianceColor {
	RED,
	BLUE
};

// Add each autonomous routine's LemLib commands in its corresponding function.
void noAuton(AllianceColor) {
	lemlib::Pose poseA(0, -64, 0);
	chassis.setPose(poseA);
	chassis.moveToPoint(0, -50, 2000, {}, false);
	chassis.moveToPose(1, -50, 90, 4000, {.forwards = false});
}
void leftStartAuton(AllianceColor) {
	chassis.moveToPoint(0, 5, 2000, {}, false);
	chassis.moveToPose(20, 15, 90, 4000, {.forwards = false});
}
void rightStartAuton(AllianceColor) {
	chassis.moveToPoint(0, 5, 2000, {}, false);
	chassis.moveToPose(20, 15, 90, 4000, {.forwards = false});
}
void skillsAuton(AllianceColor) {
	chassis.moveToPoint(0, 5, 2000, {}, false);
	chassis.moveToPose(20, 15, 90, 4000, {.forwards = false});
}

void randomBlink() {
    // Seed the random number generator using the brain's uptime
    srand(pros::millis());

    // Group the LEDs into an array to loop through them easily
    pros::adi::DigitalOut leds[] = {greenLEDH, redLEDG, greenLEDF, redLEDE, redLEDC};

    while (true) {
        for (int i = 0; i < 5; i++) {
            // Randomly pick true (1) or false (0) for each LED
            leds[i].set_value(rand() % 2);
        }

        // Rapid delay in milliseconds (lower = faster)
        pros::delay(50);
    }
}

// Each selector entry pairs the LCD label with the routine to execute in autonomous mode.
struct AutonOption {
	const char* name;
	void (*run)(AllianceColor);
};

const AutonOption autonOptions[] = {
	{"No Auton", noAuton},
	{"Left Start", leftStartAuton},
	{"Right Start", rightStartAuton},
	{"Skills", skillsAuton}
};

// Selector state is shared by touch callbacks and the competition-mode functions.
constexpr int autonCount = sizeof(autonOptions) / sizeof(autonOptions[0]);
int selectedAuton = 0;
AllianceColor selectedColor = AllianceColor::RED;
bool autonConfirmed = false;
bool selectorActive = true;

// Refresh all LCD lines to show the current choice and button hints.
void displayAutonSelection() {
	char position[16];
	char status[32];
	std::snprintf(position, sizeof(position), "Auton %d/%d", selectedAuton + 1, autonCount);
	std::snprintf(status, sizeof(status), "%s - %s",
		autonConfirmed ? "Confirmed" : "Not Confirmed",
		selectedColor == AllianceColor::RED ? "Red" : "Blue");
	pros::c::lcd_set_text(0, position);
	pros::c::lcd_set_text(1, autonOptions[selectedAuton].name);
	pros::c::lcd_set_text(2, "Left: Next Auton");
	pros::c::lcd_set_text(3, selectedColor == AllianceColor::RED ? "Right: Switch Blue" : "Right: Switch Red");
	pros::c::lcd_set_text(4, autonConfirmed ? "Centre: Undo" : "Centre: Confirm");
	pros::c::lcd_set_text(5, status);
}

// LCD left button: cycle through routines, wrapping at the ends.
void selectNextAuton() {
	if (!selectorActive) return;
	selectedAuton = (selectedAuton + 1) % autonCount;
	autonConfirmed = false;
	displayAutonSelection();
}

// LCD right button: toggle the alliance color.
void toggleAllianceColor() {
	if (!selectorActive) return;
	selectedColor = selectedColor == AllianceColor::RED
		? AllianceColor::BLUE
		: AllianceColor::RED;
	autonConfirmed = false;
	displayAutonSelection();
}

// LCD centre button toggles the confirmation message; it does not prevent later changes.
void confirmAuton() {
	if (!selectorActive) return;
	autonConfirmed = !autonConfirmed;
	displayAutonSelection();
}

/**
 * Initialize the LCD selector and register callbacks for its three buttons.
 */
void initialize() {
	chassis.calibrate();

	if (armMotor.tare_position() == PROS_ERR) {
		armBaselineCaptured = false;
		std::printf("Failed to tare arm motor encoder\n");
	} else {
		armBaselineCaptured = true;
	}

	pros::c::lcd_initialize();
	pros::c::lcd_register_btn0_cb(selectNextAuton);
	pros::c::lcd_register_btn1_cb(confirmAuton);
	pros::c::lcd_register_btn2_cb(toggleAllianceColor);
	displayAutonSelection();
	randomBlink();
}

/** Disabled-state hook. Keep this empty unless disabled-only status or cleanup is needed. */
void disabled() {
}

/**
 * Keep the selector active while disabled before a match and clear its confirmation indicator.
 */
void competition_initialize() {
	selectorActive = true;
	autonConfirmed = false;
	displayAutonSelection();
}

/**
 * Disable selector input and run the selected routine when competition autonomous starts.
 */
void autonomous() {
	selectorActive = false;
	const AutonOption selected = autonOptions[selectedAuton];
	const AllianceColor alliance = selectedColor;
	pros::c::lcd_set_text(0, "Running Auton:");
	pros::c::lcd_set_text(1, selected.name);
	pros::c::lcd_set_text(2, alliance == AllianceColor::RED ? "Alliance: Red" : "Alliance: Blue");
	selected.run(alliance);
}

/**
 * Read tank-drive joystick inputs continuously while operator control is enabled.
 */
void opcontrol() {
	selectorActive = false;
	pros::c::lcd_set_text(0, "Driver Control");

	while (true) {
		// Each joystick controls the matching side of the drivetrain.
		int leftY = controller.get_analog(pros::E_CONTROLLER_ANALOG_LEFT_Y);
		int rightY = controller.get_analog(pros::E_CONTROLLER_ANALOG_RIGHT_Y);

		// Send the joystick values to LemLib's tank-drive controller.
		chassis.tank(leftY, rightY);

		// R1 runs the toggle motor forward; R2 runs it in reverse.
		const bool r1Pressed = controller.get_digital(pros::E_CONTROLLER_DIGITAL_R1);
		const bool r2Pressed = controller.get_digital(pros::E_CONTROLLER_DIGITAL_R2);
		if (r1Pressed) {
			armMotor.move(127);
		} else if (r2Pressed) {
			armMotor.move(-127);
		} else {
			armMotor.move(0);
		}

		// Yield briefly so the loop does not consume the processor continuously.
		pros::delay(25);
	}
}