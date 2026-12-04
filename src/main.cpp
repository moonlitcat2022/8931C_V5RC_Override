// IMPORTANT THINGS TO REMEMBER:
// 1. Always include a delay ("pros::delay(20);" or similar) in loops as to not exhaust brain resources!
#include "main.h"
#include "brain_ui.hpp"
#include "lemlib/api.hpp" // IWYU pragma: keep
#include "lemlib/chassis/chassis.hpp"
// #include "liblvgl/llemu.h"
#include "pros/llemu.hpp"
#include "pros/misc.hpp"
#include "pros/motors.hpp"
#include "pros/rotation.hpp"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>

// Auton paths (maybe easier to use human-created paths instead of pure pursuit?? consider later)
ASSET(left_start_to_toggle_txt);

// Master controller used by the driver-control loop. 
pros::Controller controller(pros::E_CONTROLLER_MASTER);
// remember kids, using two controllers is legal 

// Drive motors, negative port reverses a motor.
pros::MotorGroup right_mg({9, 2}, pros::v5::MotorGears::green);
pros::MotorGroup left_mg({-20, -12}, pros::v5::MotorGears::green);

// Green-cartridge motor for the toggle and lift.
//the naming here is a bit confusing and will be fixed soonish
pros::MotorGroup armMotor({8, 16}, pros::v5::MotorGears::green, pros::v5::MotorUnits::rotations);

pros::Motor clawMotor(15, pros::v5::MotorGears::blue, pros::v5::MotorUnits::rotations);

constexpr int armMaxPower = 80;
constexpr int armSlewStep = 6;
constexpr std::int32_t armHoldVelocity = 40;

int rampArmPower(int currentPower, int targetPower) {
	const int difference = targetPower - currentPower;
	if (difference > armSlewStep) return currentPower + armSlewStep;
	if (difference < -armSlewStep) return currentPower - armSlewStep;
	return targetPower;
}

//leds go blinky blinky
pros::adi::DigitalOut greenLEDH('H');
pros::adi::DigitalOut redLEDG('G');
pros::adi::DigitalOut greenLEDF('F');
pros::adi::DigitalOut redLEDE('E');
pros::adi::DigitalOut redLEDC('C');

enum class LedStatus : std::uint8_t {
	STARTUP,
	READY,
	RUNNING,
	FAULT
};

std::atomic<LedStatus> ledStatus{LedStatus::STARTUP};

void ledStatusTask() {
	while (true) {
		bool greenH = false;
		bool greenF = false;
		bool red = false;

		switch (ledStatus.load(std::memory_order_relaxed)) {
			case LedStatus::STARTUP:
				greenH = (pros::millis() / 500) % 2 == 0;
				greenF = !greenH;
				break;
			case LedStatus::READY:
				greenH = true;
				greenF = true;
				break;
			case LedStatus::RUNNING:
				greenH = (pros::millis() % 1000) < 150;
				greenF = greenH;
				break;
			case LedStatus::FAULT:
				red = true;
				break;
		}

		greenLEDH.set_value(greenH);
		greenLEDF.set_value(greenF);
		redLEDG.set_value(red);
		redLEDE.set_value(red);
		redLEDC.set_value(red);
		pros::delay(50);
	}
}

// Calibrate this as toggle-motor rotations per inch of lift travel.
double armMotorRotationsPerInch = 1.0;
// Set this to the lift's consistent physical height when the robot initializes.
double armBaselineHeightInches = 0.0;
double armBaselinePositionRotations = 0.0;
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
pros::Imu imu(13);

// rotation sensors for odometry
pros::Rotation verticalRotationSensor(19);
pros::Rotation horizontalRotationSensor(6);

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

//poses for auton starts
	/* 
	* to find the correct starting positions, do the following:
	* 1. VEX GPS uses a really weird coordinate system. Make sure to account for the dimentions of the robot and its tracking centre.
	* 2. find the robot's theta (heading) by checking which way it will be facing
	* PLEASE DONT CHANGE WITHOUT CONSULTING ME (ZACH) OR YOU WILL PROBABLY BREAK EVERYTHING!!  
	*/
lemlib::Pose leftStart(0, -64, 0);
lemlib::Pose rightStart(-60, -37, 0);
lemlib::Pose skillsStart(0, 0, 0);

// Add each autonomous routine's LemLib commands in its corresponding function.
void noAuton(AllianceColor) {
	pros::delay(1000); // do nothing for 1 second (self explanatory)
}
void leftStartAuton(AllianceColor) {
	chassis.setPose(leftStart);
}
void rightStartAuton(AllianceColor) {
	chassis.setPose(rightStart);
}
void skillsAuton(AllianceColor) {
	chassis.setPose(skillsStart);

}

// Each selector entry pairs a display label with its autonomous routine.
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

brain_ui::AutonSelection getAutonSelection() {
	return {
		selectedAuton,
		autonCount,
		autonOptions[selectedAuton].name,
		autonConfirmed,
		selectedColor == AllianceColor::RED
	};
}

brain_ui::DebugData getDebugData() {
	const lemlib::Pose pose = chassis.getPose();
	return {
		pose.x,
		pose.y,
		pose.theta,
		imu.get_heading(),
		imu.is_calibrating(),
		verticalRotationSensor.get_position(),
		horizontalRotationSensor.get_position()
	};
}

// Touch control: cycle through routines, wrapping at the ends.
void selectNextAuton() {
	if (!selectorActive) return;
	selectedAuton = (selectedAuton + 1) % autonCount;
	autonConfirmed = false;
}

// Touch control: toggle the alliance color.
void toggleAllianceColor() {
	if (!selectorActive) return;
	selectedColor = selectedColor == AllianceColor::RED
		? AllianceColor::BLUE
		: AllianceColor::RED;
	autonConfirmed = false;
}

// Touch control toggles the confirmation message without preventing later changes.
void confirmAuton() {
	if (!selectorActive) return;
	autonConfirmed = !autonConfirmed;
}

/**
 * Initialize the brain display and its autonomous selector controls.
 */
void initialize() {
	armMotor.set_brake_mode (pros::E_MOTOR_BRAKE_HOLD) ;
	if (pros::Task::create(ledStatusTask, TASK_PRIORITY_DEFAULT, TASK_STACK_DEPTH_MIN, "LED status") ==
		nullptr) {
		std::printf("Failed to start LED status task\n");
		redLEDG.set_value(true);
		redLEDE.set_value(true);
		redLEDC.set_value(true);
	}

	if (!pros::lcd::is_initialized() && !pros::lcd::initialize()) {
		std::printf("Failed to initialize brain display\n");
	} else {
		brain_ui::initialize({
			selectNextAuton,
			confirmAuton,
			toggleAllianceColor,
			getAutonSelection,
			getDebugData
		});
	}

	chassis.calibrate();

	if (armMotor.tare_position() == PROS_ERR) {
		armBaselineCaptured = false;
		ledStatus.store(LedStatus::FAULT, std::memory_order_relaxed);
		std::printf("Failed to tare arm motor encoder\n");
	} else {
		armBaselinePositionRotations = armMotor.get_position();
		armBaselineCaptured = std::isfinite(armBaselinePositionRotations);
		ledStatus.store(armBaselineCaptured ? LedStatus::READY : LedStatus::FAULT,
			std::memory_order_relaxed);
		if (!armBaselineCaptured) {
			std::printf("Failed to capture arm baseline position\n");
		}
	}
}

/** Show ready status while disabled, unless startup detected a fault. */
void disabled() {
	ledStatus.store(armBaselineCaptured ? LedStatus::READY : LedStatus::FAULT,
		std::memory_order_relaxed);
}

/**
 * Keep the selector active while disabled before a match and clear its confirmation indicator.
 */
void competition_initialize() {
	selectorActive = true;
	autonConfirmed = false;
	ledStatus.store(armBaselineCaptured ? LedStatus::READY : LedStatus::FAULT,
		std::memory_order_relaxed);
	brain_ui::showSelection(getAutonSelection());
}

/**
 * Disable selector input and run the selected routine when competition autonomous starts.
 */
void autonomous() {
	selectorActive = false;
	ledStatus.store(armBaselineCaptured ? LedStatus::RUNNING : LedStatus::FAULT,
		std::memory_order_relaxed);
	const AutonOption selected = autonOptions[selectedAuton];
	const AllianceColor alliance = selectedColor;
	brain_ui::showStatus("AUTONOMOUS", selected.name,
		alliance == AllianceColor::RED ? "RED ALLIANCE" : "BLUE ALLIANCE");
	selected.run(alliance);
}

/**
 * Read tank-drive joystick inputs continuously while operator control is enabled.
 */
void opcontrol() {
	selectorActive = false;
	ledStatus.store(armBaselineCaptured ? LedStatus::RUNNING : LedStatus::FAULT,
		std::memory_order_relaxed);
	brain_ui::showStatus("DRIVER CONTROL", "", "");
	int armPower = 0;
	double armLowerLimit = armBaselinePositionRotations;
	const double initialArmPosition = armMotor.get_position();
	if (std::isfinite(initialArmPosition) &&
		initialArmPosition > armBaselinePositionRotations) {
		armLowerLimit = initialArmPosition;
	}
	bool armHoldingAtLowerLimit = false;
	bool armPositionReadFailureLogged = false;
	bool armHoldFailureLogged = false;

	while (true) {
		// Each joystick controls the matching side of the drivetrain.
		int leftY = controller.get_analog(pros::E_CONTROLLER_ANALOG_LEFT_Y);
		int rightY = controller.get_analog(pros::E_CONTROLLER_ANALOG_RIGHT_Y);

		// Send the joystick values to LemLib's tank-drive controller.
		chassis.tank(leftY, rightY);

		// R1 raises the arm; R2 lowers it.
		const bool r1Pressed = controller.get_digital(pros::E_CONTROLLER_DIGITAL_R1);
		const bool r2Pressed = controller.get_digital(pros::E_CONTROLLER_DIGITAL_R2);
		int armTargetPower = 0;
		if (r1Pressed) {
			armTargetPower = -armMaxPower;
		} else if (r2Pressed) {
			armTargetPower = armMaxPower;
		}
		const double armPosition = armMotor.get_position();
		if (!std::isfinite(armPosition)) {
			if (armTargetPower > 0) armTargetPower = 0;
			if (armPower > 0) armPower = 0;
			if (armHoldingAtLowerLimit) {
				armMotor.move(0);
				armHoldingAtLowerLimit = false;
			}
			if (!armPositionReadFailureLogged) {
				std::printf("Failed to read arm position; blocking downward movement\n");
				armPositionReadFailureLogged = true;
			}
			armPower = rampArmPower(armPower, armTargetPower);
			armMotor.move(armPower);
		} else {
			armPositionReadFailureLogged = false;
			if (armLowerLimit > armBaselinePositionRotations &&
				armPosition <= armBaselinePositionRotations) {
				armLowerLimit = armBaselinePositionRotations;
			}

			if (armTargetPower >= 0 &&
				(armHoldingAtLowerLimit || armPosition >= armLowerLimit)) {
				armPower = 0;
				if (!armHoldingAtLowerLimit) {
					if (armMotor.move_absolute(armLowerLimit, armHoldVelocity) == PROS_ERR) {
						if (!armHoldFailureLogged) {
							std::printf("Failed to engage arm lower-limit hold\n");
							armHoldFailureLogged = true;
						}
						armMotor.move(0);
					} else {
						armHoldingAtLowerLimit = true;
						armHoldFailureLogged = false;
					}
				}
			} else {
				armHoldingAtLowerLimit = false;
				armHoldFailureLogged = false;
				armPower = rampArmPower(armPower, armTargetPower);
				armMotor.move(armPower);
			}
		}

		// Yield briefly so the brain does not implode.
		pros::delay(25);
	}
}