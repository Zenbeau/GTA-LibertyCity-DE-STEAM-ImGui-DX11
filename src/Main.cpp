#define WIN32_LEAN_AND_MEAN
#include "TrainerLog.h"
#include "TrainerNavigation.h"
#include "../ext/MinHook/MinHook.h"
#if _WIN64 
#pragma comment(lib, "../ext/MinHook/libMinHook.x64.lib")
#else
#pragma comment(lib, "../ext/MinHook/libMinHook.x86.lib")
#endif

#include "../ext/ImGui/imgui.h"
#include "../ext/ImGui/imgui_internal.h"
#include "../ext/ImGui/imgui_impl_win32.h"
#include "../ext/ImGui/imgui_impl_dx11.h"
#include <d3d11.h>
#pragma comment(lib, "d3d11.lib")

#include <iostream>
#include <vector>
#include <cmath>
#include <atomic>
#include "TrainerInputCapture.h"
#include <Windows.h>
#include "globals.h"
#include <mmsystem.h>  // for playing sounds
#include "../ext/assets/Font.h"
#include "appearance.h"
#pragma comment(lib, "Winmm.lib")  // for playing sounds

// Globals
HINSTANCE dll_handle;

bool ShowMenu = false; // used to toggle menu
std::atomic<bool> Detach_ImGui{ false };

// Gets "LibertyCity.exe" base module address
HMODULE hModule = GetModuleHandle(NULL);
uintptr_t moduleBase = reinterpret_cast<uintptr_t>(hModule);

// Godmode
bool godmode_Flag = false;
uintptr_t JumpBack0{};

// One Hit Kill
bool ohk_Flag{};
uintptr_t JumpBack1{};
float dmgVal{ 2000 };

// Infinite Stamina
bool stamina_Flag{ false };
static float staminaValue{};

// Infinite Ammo
bool ammo_Flag{};
uintptr_t JumpBack2{};
uintptr_t conditionaljumpA{ moduleBase + 0x117E07F };

// Wanted Level
bool wanted_Flag{};
uintptr_t JumpBack3{};
static DWORD wantedLevel{};
static DWORD chaosLevel{};

// Infinite Vehicle Health
bool vehicleHP_Flag{};
static float vehicleHP{ 1000 };
// Repair Vehicle
bool vehicle_Repair_Flag{};

// Independent horizontal movement and vertical flight; each pair shares one modifier.
bool pSpeed_Flag = false;
bool pFly_Flag = false;
float playerSpeed{ 0.55f };
bool vSpeed_Flag = false;
bool vFly_Flag = false;
bool controllerVehicleFlyActive = false;
float vehicleSpeed{ 0.60f };

// Automatic Vehicle Fly rotation hook
uintptr_t JumpBack7{};

// Teleport to Waypoint
//bool waypoint_Flag{};
uintptr_t waypointBase{};
uintptr_t JumpBack4{};

// Freeze Mission Timer
bool timer1_Flag{};
uintptr_t JumpBack5{};

// Change Time of Day
bool time_Flag{};

// Free Mouse Cursor
uintptr_t JumpBack6{};

// Main Thread
uintptr_t JumpBack8{};

// Pickup Coords (Hidden packages, rampage, bribes etc.)
//bool Pickup_Flag{};
uintptr_t JumpBack9{};
uintptr_t HiddenPackage_Coords{};
uintptr_t Rampage_Coords{};
uintptr_t moduleAddressA{ moduleBase + 0x516DE74 };
uintptr_t moduleAddressB{ moduleBase + 0x516DE70 };

// boolean checks to avoid 0x8000 hotkeys from spamming
bool insertLast = false;
bool num0Last = false, num1Last = false, num2Last = false, num3Last = false, num4Last = false;
bool num5Last = false, num6Last = false, num7Last = false, num8Last = false, num9Last = false;
bool f6Last = false, f7Last = false;

uintptr_t Get_Player_Object()  // player object only
{
	return *(uintptr_t*)(moduleBase + 0x4D9FC88);
}

uintptr_t Get_Vehicle_Object2()  // vehicle object only
{
	return *(uintptr_t*)(moduleBase + 0x516DF08);
}

uintptr_t Get_PlayerVehicle_Object()  // player + vehicle shared object
{
	return *(uintptr_t*)(moduleBase + 0x4D9FB48);
}

// Function for access rights to a specific memory with specific length ... setting bytes / hook/inject
bool Far_Hook(void* hookAddress, void* functionA, size_t len)
{
	if (len < 14)
	{
		return false;
	}

	DWORD protection;
	TRAINER_LOG_WIN32("VirtualProtect", VirtualProtect(hookAddress, len, PAGE_EXECUTE_READWRITE, &protection));

	memset(hookAddress, 0x00, len);

	*(WORD*)hookAddress = 0x25FF; //Far jump
	*(uintptr_t*)((uintptr_t)hookAddress + 6) = (uintptr_t)(functionA);

	if (len > 14)
	{
		uintptr_t nop_offset = (uintptr_t)hookAddress + 14;

		memset((void*)nop_offset, 0x90, len - 14);
	}

	DWORD temp;
	TRAINER_LOG_WIN32("VirtualProtect", VirtualProtect(hookAddress, len, protection, &temp));

	return true;
}

// Function for restoring bytes back 
void setmemory_back(void* AddressHere, BYTE* value, unsigned int Length)
{
	DWORD Protector;
	TRAINER_LOG_WIN32("VirtualProtect", VirtualProtect(AddressHere, Length, PAGE_EXECUTE_READWRITE, &Protector));

	memcpy(AddressHere, value, Length); // No need to cast value to BYTE*

	DWORD Temporary;
	TRAINER_LOG_WIN32("VirtualProtect", VirtualProtect(AddressHere, Length, Protector, &Temporary));
}

namespace mem
{
	uintptr_t FindAddress(uintptr_t ptr, std::vector<unsigned int> offsets)
	{
		uintptr_t address = ptr;
		for (unsigned int i = 0; i < offsets.size(); ++i)
		{
			address = *(uintptr_t*)address;

			if (address == NULL)
			{
				break;
			}

			address += offsets[i];
		}
		return address;
	}
}

extern HWND window;

struct FlyControllerInput
{
	float stickX = 0.0f;
	float stickY = 0.0f;
	bool move = false;
	bool connected = false;
	bool ascend = false;
	bool descend = false;
};

static FlyControllerInput GetFlyControllerInput()
{
	FlyControllerInput input;
	if (ShowMenu || GetForegroundWindow() != window)
		return input;

	XINPUT_STATE state{};
	if (!TrainerInputCapture::ReadControllerState(state))
		return input;

	const XINPUT_GAMEPAD& pad = state.Gamepad;
	input.connected = true;
	input.move = (pad.wButtons & XINPUT_GAMEPAD_A) != 0;
	input.ascend = (pad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
	input.descend = (pad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0;

	const float x = static_cast<float>(pad.sThumbLX);
	const float y = static_cast<float>(pad.sThumbLY);
	const float magnitude = std::sqrt(x * x + y * y);
	if (magnitude > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)
	{
		const float amount = (magnitude - XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE) /
			(32767.0f - XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
		const float scale = (amount < 1.0f ? amount : 1.0f) / magnitude;
		input.stickX = x * scale;
		input.stickY = y * scale;
	}
	return input;
}

// Flight commands are applied on the game thread. Positions are moved only by
// the native physics/collision solver, never by Fly writing matrix coordinates.
struct FlightGravityState
{
	uintptr_t entity = 0; // Registered engine reference: cleared on destruction.
	bool originallyEnabled = false;
};

static FlightGravityState playerFlightGravity, vehicleFlightGravity;
static std::atomic<bool> flightCleanupComplete{ false };

static uintptr_t GetOccupiedPlayerVehicle()
{
	const uintptr_t player = Get_Player_Object();
	// Verified in CPlayerPed_ProcessControl (+1107000). The vehicle pointer
	// alone remains populated after exiting; bInVehicle must also be checked.
	return player && *(BYTE*)(player + 0x4A0) ?
		*(uintptr_t*)(player + 0x498) : 0;
}

static void ReleaseFlightGravity(FlightGravityState& state)
{
	if (state.entity)
	{
		BYTE& flags = *(BYTE*)(state.entity + 0x1F2);
		flags = (flags & ~2u) | (state.originallyEnabled ? 2u : 0u);
		*(float*)(state.entity + 0x11C) = 0.0f;
		if (state.originallyEnabled && (*(DWORD*)(state.entity + 0x6C) & 7) == 2)
		{
			// GTA III can put a motionless hovering automobile to sleep.
			// CAutomobile_ProcessControl (+1153800) then skips gravity until
			// its sleep counter is reset; restoring bApplyGravity alone is insufficient.
			*(BYTE*)(state.entity + 0x191) = 0;
			*(DWORD*)(state.entity + 0x6C) &= ~0x400u; // bIsStatic; keep collision enabled.
			if (!*(uintptr_t*)(state.entity + 0x188))
			{
				using AddToMovingList = void(__fastcall*)(uintptr_t);
				reinterpret_cast<AddToMovingList>(moduleBase + 0x108F050)(state.entity);
			}
		}
		// III exposes PruneReferences rather than VC's per-pointer cleanup helper.
		// Clear our pointer first; native pruning returns its now-unused node to the pool.
		const uintptr_t releasedEntity = state.entity;
		state.entity = 0;
		using PruneReferences = void(__fastcall*)(uintptr_t);
		reinterpret_cast<PruneReferences>(moduleBase + 0x10A20B0)(releasedEntity);
	}
	state = {};
}

static bool HoldFlightGravity(FlightGravityState& state, uintptr_t entity)
{
	if (state.entity != entity)
	{
		ReleaseFlightGravity(state);
		state.entity = entity;
		state.originallyEnabled = (*(BYTE*)(entity + 0x1F2) & 2) != 0;
		using RegisterReference = void(__fastcall*)(uintptr_t, uintptr_t*, bool);
		reinterpret_cast<RegisterReference>(moduleBase + 0x10A1FE0)(entity, &state.entity, false);
		// RegisterReference can fail if the game's reference pool is full.
		// In that case leave gravity intact and retain no unregistered pointer.
		bool registered = false;
		uintptr_t node = *(uintptr_t*)(entity + 0x88);
		for (int count = 0; node && count < 1024; ++count)
		{
			if (*(uintptr_t*)(node + 8) == reinterpret_cast<uintptr_t>(&state.entity))
			{
				registered = true;
				break;
			}
			node = *(uintptr_t*)node;
		}
		if (!registered)
		{
			state = {};
			return false;
		}
	}
	// Only bApplyGravity changes. Collision, collision forces and world
	// registration remain enabled. Verified in CPhysical_ProcessControl.
	*(BYTE*)(entity + 0x1F2) &= ~2u;
	return true;
}

static float GetFlightSpeed(float speed)
{
	if (GetAsyncKeyState('T') & 0x8000) speed *= 2.0f;
	else if (GetAsyncKeyState('G') & 0x8000) speed *= 0.5f;
	return speed;
}

static void GetFlightCameraHeading(float& x, float& y)
{
	x = *(float*)(moduleBase + 0x4D9F88C);
	y = -*(float*)(moduleBase + 0x4D9F888);
	const float length = std::sqrt(x * x + y * y);
	if (std::isfinite(length) && length > 0.0001f)
	{
		x /= length;
		y /= length;
	}
	else
	{
		x = 0.0f;
		y = 1.0f;
	}
}

static void SetFlightHorizontalVelocity(uintptr_t entity, float speed, float x, float y)
{
	const float length = std::sqrt(x * x + y * y);
	if (!std::isfinite(length)) return;
	// Combining keyboard and controller must not bypass the velocity bound.
	const float scale = length > 1.0f ? speed / length : speed;
	*(float*)(entity + 0x114) = x * scale;
	*(float*)(entity + 0x118) = y * scale;
}

static void SetLevelVehicleHeading(uintptr_t matrix, float forwardX, float forwardY);
static uintptr_t playerFlightMovementEntity = 0;
static bool playerFlightMovementApplied = false;

static bool TraceFlightGround(uintptr_t entity, const float* origin, float endZ, void* contact)
{
	float end[3] = { origin[0], origin[1], endZ };
	uintptr_t hitEntity = 0;
	using LineOfSight = bool(__fastcall*)(const float*, const float*, void*, uintptr_t*,
		bool, bool, bool, bool, bool, bool, bool, uintptr_t, void*, float);
	return reinterpret_cast<LineOfSight>(moduleBase + 0x10A8F30)(origin, end, contact,
		&hitEntity, true, true, false, true, true, false, false, entity, nullptr, 0.0f);
}

static bool PlayerHasGroundContact(uintptr_t player, uintptr_t matrix)
{
	if ((*(DWORD*)(player + 0x224) & 1) != 0) return true;
	// Use the same foot height as CPed_ProcessEntityCollision (+10D0850).
	using FootHeight = float(__fastcall*)(uintptr_t);
	const float height = reinterpret_cast<FootHeight>(moduleBase + 0x10E0CE0)(player);
	if (!std::isfinite(height) || height <= 0.0f || height > 10.0f) return false;
	float origin[3] = { *(float*)(matrix + 0x30), *(float*)(matrix + 0x34),
		*(float*)(matrix + 0x38) };
	alignas(16) float contact[20] = {};
	const bool hit = TraceFlightGround(player, origin, origin[2] - height - 0.10f, contact);
	return hit && std::isfinite(contact[2]) && std::isfinite(contact[6]) &&
		contact[6] >= 0.5f && origin[2] - height - contact[2] <= 0.10f &&
		*(float*)(player + 0x11C) <= 0.0f;
}

void PlayerFly_Function()
{
	const uintptr_t player = Get_Player_Object();
	const uintptr_t matrix = player ? (player + 8) : 0;
	if (!matrix || GetOccupiedPlayerVehicle())
	{
		ReleaseFlightGravity(playerFlightGravity);
		playerFlightMovementEntity = 0;
		playerFlightMovementApplied = false;
		return;
	}
	if (playerFlightMovementEntity != player)
	{
		playerFlightMovementEntity = player;
		playerFlightMovementApplied = false;
	}
	const FlyControllerInput controller = GetFlyControllerInput();
	const float speed = GetFlightSpeed(playerSpeed);
	float forwardX, forwardY;
	GetFlightCameraHeading(forwardX, forwardY);
	const bool keyboardForward = (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
	const float x = controller.move ? controller.stickX : 0.0f;
	const float y = (keyboardForward ? 1.0f : 0.0f) + (controller.move ? controller.stickY : 0.0f);
	const float directionX = forwardX * y + forwardY * x;
	const float directionY = forwardY * y - forwardX * x;
	const bool moving = pSpeed_Flag && (directionX != 0.0f || directionY != 0.0f);
	const bool up = pFly_Flag && ((GetAsyncKeyState(VK_SPACE) & 0x8000) || controller.ascend);
	const bool down = pFly_Flag && ((GetAsyncKeyState(VK_CAPITAL) & 0x8000) || controller.descend);
	const bool grounded = PlayerHasGroundContact(player, matrix);
	if (!pFly_Flag)
		ReleaseFlightGravity(playerFlightGravity);
	else if (grounded && !up)
	{
		// Retain native standing and gravity for horizontal movement on the floor.
		// Only ascent leaves standing; releasing movement on ground stops sliding.
		ReleaseFlightGravity(playerFlightGravity);
		*(float*)(player + 0x11C) = (*(DWORD*)(player + 0x224) & 1) ? 0.0f : -0.02f;
	}
	else
	{
		if (!HoldFlightGravity(playerFlightGravity, player)) return;
		if (up) *(DWORD*)(player + 0x224) &= ~1u;
		const float flySpeed = GetFlightSpeed(playerSpeed);
		*(float*)(player + 0x11C) = up ? flySpeed : (down ? -flySpeed : 0.0f);
	}
	if (moving)
	{
		SetFlightHorizontalVelocity(player, speed, directionX, directionY);
		// CPed_UpdatePosition (+10CB3C0) constructs forward=(-sin(h),cos(h)).
		// Keep current/target headings and the collision/render matrix in agreement.
		const float heading = std::atan2(-directionX, directionY);
		*(float*)(player + 0x44C) = heading;
		*(float*)(player + 0x450) = heading;
		SetLevelVehicleHeading(matrix, directionX, directionY);
	}
	else if ((!grounded && pSpeed_Flag) || playerFlightMovementApplied)
	{
		// Releasing Speed movement stops momentum without another A press.
		SetFlightHorizontalVelocity(player, 0.0f, 0.0f, 0.0f);
	}
	playerFlightMovementApplied = moving;
}

using PlayerProcessControl = void(__fastcall*)(uintptr_t);
static PlayerProcessControl originalPlayerProcessControl = nullptr;

static void __fastcall FlightPlayerProcessControl(uintptr_t entity)
{
	originalPlayerProcessControl(entity);
	// Native control updates standing/tasks first. Set flight velocity afterwards,
	// before world collision, including when a stationary ped skips collision.
	if (!Detach_ImGui.load() && (pFly_Flag || pSpeed_Flag || playerFlightMovementApplied) &&
		entity == Get_Player_Object())
		PlayerFly_Function();
}

struct ControllerVehicleFlightState
{
	uintptr_t vehicle = 0;
	bool hovering = false;
	bool landed = false;
	bool descending = false;
	float lastZ = 0.0f;
	ULONGLONG descentBlockedSince = 0;
};

static ControllerVehicleFlightState controllerVehicleFlight;

static void ResetControllerVehicleFlight()
{
	controllerVehicleFlyActive = false;
	ReleaseFlightGravity(vehicleFlightGravity);
	controllerVehicleFlight = {};
}

static void SetLevelVehicleHeading(uintptr_t matrix, float forwardX, float forwardY)
{
	const float length = std::sqrt(forwardX * forwardX + forwardY * forwardY);
	if (!std::isfinite(length))
		return;
	if (length < 0.0001f)
	{
		// A car pointing vertically has no usable horizontal forward vector.
		forwardX = 0.0f;
		forwardY = 1.0f;
	}
	else
	{
		forwardX /= length;
		forwardY /= length;
	}
	// Verified in CPhysical_ApplyTurnSpeed (LibertyCity.exe+1090DA0):
	// matrix +0 = right, +10 = forward, +20 = up; preserve row padding/flags.
	*(float*)(matrix + 0x00) = forwardY;
	*(float*)(matrix + 0x04) = -forwardX;
	*(float*)(matrix + 0x08) = 0.0f;
	*(float*)(matrix + 0x10) = forwardX;
	*(float*)(matrix + 0x14) = forwardY;
	*(float*)(matrix + 0x18) = 0.0f;
	*(float*)(matrix + 0x20) = 0.0f;
	*(float*)(matrix + 0x24) = 0.0f;
	*(float*)(matrix + 0x28) = 1.0f;
}

static bool VehicleHasWheelContact(uintptr_t vehicle)
{
	// CAutomobile vtable and previous suspension compression verified in
	// CAutomobile constructor / ProcessControl, then sampled through CE.
	// Restrict these subclass fields to the verified automobile layout.
	if (*(uintptr_t*)vehicle != moduleBase + 0x4079E98) return false;
	int supportedWheels = 0;
	for (int i = 0; i < 4; ++i)
	{
		const float compression = *(float*)(vehicle + 0x63C + i * sizeof(float));
		if (std::isfinite(compression) && compression >= -0.25f && compression < 0.999f)
			++supportedWheels;
	}
	return supportedWheels >= 2;
}

static float GetVehicleDescentSpeed(uintptr_t vehicle, uintptr_t matrix, float speed)
{
	// Native CEntity_GetColModel; bounding-box min Z verified against collision code.
	using GetColModel = uintptr_t(__fastcall*)(uintptr_t);
	const uintptr_t colModel = ((GetColModel)(moduleBase + 0x1073690))(vehicle);
	if (!colModel) return speed;
	const float minZ = *(float*)(colModel + 0x1C);
	if (!std::isfinite(minZ) || minZ > 0.0f || minZ < -10.0f) return speed;
	const float timeStep = *(float*)(moduleBase + 0x503A5BC);
	if (!std::isfinite(timeStep) || timeStep <= 0.0f) return speed;
	// Brake only within the final few units; allow for wheels below the body.
	const float approach = 1.0f + speed * timeStep * 2.0f;
	float origin[3] = { *(float*)(matrix + 0x30), *(float*)(matrix + 0x34),
		*(float*)(matrix + 0x38) };
	alignas(16) float contact[20] = {};
	const bool hit = TraceFlightGround(vehicle, origin,
		origin[2] + minZ - 0.35f - approach, contact);
	// Upward-facing surfaces only: a wall must not trigger landing braking.
	if (!hit || !std::isfinite(contact[2]) || contact[6] < 0.5f) return speed;
	const float clearance = origin[2] + minZ - 0.35f - contact[2];
	if (clearance >= approach) return speed;
	const float touchdownSpeed = speed < 0.06f ? speed : 0.06f;
	const float ratio = clearance > 0.0f ? clearance / approach : 0.0f;
	return touchdownSpeed + (speed - touchdownSpeed) * ratio;
}

static uintptr_t vehicleSpeedMovementEntity = 0;
static bool vehicleSpeedMovementApplied = false;

static void VehicleSpeed_Function()
{
	const uintptr_t vehicle = GetOccupiedPlayerVehicle();
	const uintptr_t matrix = vehicle ? (vehicle + 8) : 0;
	if (!matrix)
	{
		vehicleSpeedMovementEntity = 0;
		vehicleSpeedMovementApplied = false;
		return;
	}
	if (vehicleSpeedMovementEntity != vehicle)
	{
		vehicleSpeedMovementEntity = vehicle;
		vehicleSpeedMovementApplied = false;
	}
	const FlyControllerInput controller = GetFlyControllerInput();
	const bool keyboardForward = (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
	const float x = controller.move ? controller.stickX : 0.0f;
	const float y = (keyboardForward ? 1.0f : 0.0f) + (controller.move ? controller.stickY : 0.0f);
	const bool moving = vSpeed_Flag && (x != 0.0f || y != 0.0f);
	if (moving)
	{
		float forwardX, forwardY;
		GetFlightCameraHeading(forwardX, forwardY);
		const float directionX = forwardX * y + forwardY * x;
		const float directionY = forwardY * y - forwardX * x;
		SetFlightHorizontalVelocity(vehicle, GetFlightSpeed(vehicleSpeed), directionX, directionY);
		// Horizontal steering belongs to Speed, independently of hover/Fly.
		SetLevelVehicleHeading(matrix, directionX, directionY);
		*(float*)(vehicle + 0x120) = 0.0f;
		*(float*)(vehicle + 0x124) = 0.0f;
		*(float*)(vehicle + 0x128) = 0.0f;
	}
	else if (vehicleSpeedMovementApplied || (vSpeed_Flag && controllerVehicleFlyActive))
		SetFlightHorizontalVelocity(vehicle, 0.0f, 0.0f, 0.0f);
	vehicleSpeedMovementApplied = moving;
}

void VehicleFly_Function()
{
	const uintptr_t vehicle = GetOccupiedPlayerVehicle();
	const uintptr_t matrix = vehicle ? (vehicle + 8) : 0;
	if (!matrix)
	{
		ResetControllerVehicleFlight(); // Exited: restore gravity on the old car.
		return;
	}
	const float z = *(float*)(matrix + 0x38);
	if (controllerVehicleFlight.vehicle != vehicle ||
		(controllerVehicleFlight.hovering && vehicleFlightGravity.entity != vehicle))
	{
		ResetControllerVehicleFlight();
		controllerVehicleFlight.vehicle = vehicle;
		controllerVehicleFlight.lastZ = z;
	}
	const FlyControllerInput controller = GetFlyControllerInput();
	const bool up = (GetAsyncKeyState(VK_SPACE) & 0x8000) || (controller.move && controller.ascend);
	const bool down = (GetAsyncKeyState(VK_CAPITAL) & 0x8000) || (controller.move && controller.descend);
	bool groundContact = VehicleHasWheelContact(vehicle);
	// Other vehicle types: confirm that native collision stopped descent,
	// rather than treating every wall contact as a landing.
	const bool blockedDown = controllerVehicleFlight.descending &&
		(*(DWORD*)(vehicle + 0x6C) & 0x200) &&
		std::fabs(z - controllerVehicleFlight.lastZ) < 0.01f &&
		std::fabs(*(float*)(vehicle + 0x11C)) < 0.02f;
	const ULONGLONG now = GetTickCount64();
	if (blockedDown)
	{
		if (!controllerVehicleFlight.descentBlockedSince)
			controllerVehicleFlight.descentBlockedSince = now;
		groundContact |= now - controllerVehicleFlight.descentBlockedSince >= 120;
	}
	else controllerVehicleFlight.descentBlockedSince = 0;
	controllerVehicleFlight.lastZ = z;
	if (down && !up && groundContact)
	{
		controllerVehicleFlight.hovering = false;
		controllerVehicleFlight.landed = true;
		controllerVehicleFlight.descending = false;
		controllerVehicleFlyActive = false;
		ReleaseFlightGravity(vehicleFlightGravity);
		return; // Held D-pad Down cannot repeatedly force a grounded car down.
	}
	if (up)
	{
		controllerVehicleFlight.landed = false;
		controllerVehicleFlight.hovering = true;
	}
	if (controllerVehicleFlight.landed && down && !up)
	{
		controllerVehicleFlyActive = false;
		ReleaseFlightGravity(vehicleFlightGravity);
		return;
	}
	controllerVehicleFlyActive = up || controllerVehicleFlight.hovering ||
		(down && !controllerVehicleFlight.landed);
	if (!controllerVehicleFlyActive)
	{
		ReleaseFlightGravity(vehicleFlightGravity);
		controllerVehicleFlight.descending = false;
		return; // Normal grounded driving when no flight input is held.
	}
	if (!HoldFlightGravity(vehicleFlightGravity, vehicle))
	{
		controllerVehicleFlyActive = false;
		return;
	}
	const float speed = GetFlightSpeed(vehicleSpeed);
	const float directionX = *(float*)(vehicle + 0x114);
	const float directionY = *(float*)(vehicle + 0x118);
	if (vSpeed_Flag && directionX * directionX + directionY * directionY > 0.0001f)
		SetLevelVehicleHeading(matrix, directionX, directionY);
	else SetLevelVehicleHeading(matrix, *(float*)(matrix + 0x10), *(float*)(matrix + 0x14));
	// Use the selected vertical speed until the ground is close.
	const float downSpeed = down && !up ? GetVehicleDescentSpeed(vehicle, matrix, speed) : speed;
	*(float*)(vehicle + 0x11C) = up ? speed : (down ? -downSpeed : 0.0f);
	controllerVehicleFlight.descending = down && !up;
}

float XPos = 0.0f;
float YPos = 0.0f;
float ZPos = 0.0f;
float XPos2 = 0.0f;
float YPos2 = 0.0f;
float ZPos2 = 0.0f;

void SaveLocation()  // Save Location for Teleport
{
	uintptr_t playerObj = Get_PlayerVehicle_Object();
	if (playerObj)
	{
		// Save Current Location Coordinates
		XPos = *(float*)((uintptr_t)playerObj + 0x38);
		YPos = *(float*)((uintptr_t)playerObj + 0x3C);
		ZPos = *(float*)((uintptr_t)playerObj + 0x40);
	}
}

void LoadLocation()  // Teleport to Saved Location
{
	uintptr_t playerObj = Get_PlayerVehicle_Object();
	if (playerObj)
	{
		// Save Coordinates for Undo Teleport
		XPos2 = *(float*)((uintptr_t)playerObj + 0x38);
		YPos2 = *(float*)((uintptr_t)playerObj + 0x3C);
		ZPos2 = *(float*)((uintptr_t)playerObj + 0x40);

		if (XPos != 0 && YPos != 0 && ZPos != 0)
		{
			// Load Coordinates to Teleport to Saved Location
			*(float*)((uintptr_t)playerObj + 0x38) = XPos;
			*(float*)((uintptr_t)playerObj + 0x3C) = YPos;
			*(float*)((uintptr_t)playerObj + 0x40) = ZPos;
		}
	}
}

void UndoLocation()
{
	uintptr_t playerObj = Get_PlayerVehicle_Object();
	if (playerObj && XPos2 != 0 && YPos2 != 0 && ZPos2 != 0)
	{
		*(float*)((uintptr_t)playerObj + 0x38) = XPos2;
		*(float*)((uintptr_t)playerObj + 0x3C) = YPos2;
		*(float*)((uintptr_t)playerObj + 0x40) = ZPos2;
	}
}

void WaypointTeleport()
{
	uintptr_t playerObj = Get_PlayerVehicle_Object();
	float waypointX = 0.0f;
	float waypointY = 0.0f;
	float waypointZ = 0.0f;
	
	if (waypointBase && playerObj)
	{
		// store waypoint coordinates in variables
		waypointX = *(float*)((uintptr_t)waypointBase + 0x0);
		waypointY = *(float*)((uintptr_t)waypointBase + 0x4);
		waypointZ = *(float*)((uintptr_t)waypointBase + 0x10);

		// teleport to those waypoint coordinates if waypoints aren't pointing to default centre of map (coordinate 0)
		if (waypointX != 0 && waypointY != 0 && waypointZ != 0)
		{
			*(float*)((uintptr_t)playerObj + 0x38) = waypointX;
			*(float*)((uintptr_t)playerObj + 0x3C) = waypointY;
			*(float*)((uintptr_t)playerObj + 0x40) = waypointZ + 10.0f;  // Z Increase (teleport higher so player doesn't fall through ground)
		}
	}
}

void Pickup_Teleport(uintptr_t PickupCoords)
{
	uintptr_t playerObj = Get_Player_Object();
	float pickupX = 0.0f;
	float pickupY = 0.0f;
	float pickupZ = 0.0f;

	if (PickupCoords && playerObj)
	{
		// store pickup coordinates in variables
		pickupX = *(float*)((uintptr_t)PickupCoords - 0x4);
		pickupY = *(float*)((uintptr_t)PickupCoords + 0x0);
		pickupZ = *(float*)((uintptr_t)PickupCoords + 0x4);

		if (pickupX != 0 && pickupY != 0 && pickupZ != 0)
		{
			*(float*)((uintptr_t)playerObj + 0x38) = pickupX;
			*(float*)((uintptr_t)playerObj + 0x3C) = pickupY;
			*(float*)((uintptr_t)playerObj + 0x40) = pickupZ;
		}
	}
}

uintptr_t* time_Base = reinterpret_cast<uintptr_t*>(moduleBase + 0x4FC3066);  // Hours (Clock)

void increase_Time_Of_Day()
{
	BYTE timeIncrement{ 1 };

	if (time_Base)
	{
		BYTE time_Value = *(BYTE*)(time_Base);

		if (time_Value <= 22)
		*(BYTE*)(time_Base) = time_Value + timeIncrement;
	}
}

void decrease_Time_Of_Day()
{
	BYTE timeIncrement{ 1 };

	if (time_Base)
	{
		BYTE time_Value = *(BYTE*)(time_Base);

		if (time_Value >= 1)
		*(BYTE*)(time_Base) = time_Value - timeIncrement;
	}
}

// Wanted Level
typedef void(__fastcall* _Wanted_Level)(uintptr_t wanted_Obj, int stars);
_Wanted_Level Wanted_Level;

void Set_Wanted(int stars_var)
{
	uintptr_t wanted_Object = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8 });  // Wanted Object
	Wanted_Level(*(uintptr_t*)wanted_Object, stars_var);
}

// Fix Vehicles (fixes cosmetic damage. to restore health you have to set vehicle health offset 0x330 to 1000.0f)
typedef void(__thiscall* _Fix_Vehicle)(uintptr_t vehicle);
_Fix_Vehicle Fix_Vehicle;

void Repair_Vehicle()
{
	uintptr_t vehicleBase = *reinterpret_cast<uintptr_t*>(moduleBase + 0x516DF08);
	if (vehicleBase)
	{
		uintptr_t vehClass = *reinterpret_cast<uintptr_t*>(vehicleBase + 0x0);

		if (vehClass == moduleBase + 0x04079E98) // cars, dodo
		{
			*(float*)(vehicleBase + 0x330) = 1000.0f;
			Fix_Vehicle(vehicleBase);
		}
		else if (vehClass == moduleBase + 0x04079D00) // boats
		{
			*(float*)(vehicleBase + 0x330) = 1000.0f;
		}
	}
}

// Vehicle Color Changer
typedef void(__fastcall* _Color_Changer)(uintptr_t cObj);
_Color_Changer Color_Changer;

void Change_VehicleColor(int selectedItem)
{
	uintptr_t vehicleBase_Ptr = mem::FindAddress(moduleBase + 0x516DF08, { });

	if (vehicleBase_Ptr)
	{
		uintptr_t vehicleBase = *(uintptr_t*)(vehicleBase_Ptr);

		switch (selectedItem)
		{
			case 0:	// Purple
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 5;
				*(BYTE*)(vehicleBase + 0x2A1) = 5;
				Color_Changer(vehicleBase);
				break;
			}
			case 1:	// Green
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 46;
				*(BYTE*)(vehicleBase + 0x2A1) = 46;
				Color_Changer(vehicleBase);
				break;
			}
			case 2: // Yellow
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 6;
				*(BYTE*)(vehicleBase + 0x2A1) = 6;
				Color_Changer(vehicleBase);
				break;
			}
			case 3:	// Yellow 2
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 36;
				*(BYTE*)(vehicleBase + 0x2A1) = 36;
				Color_Changer(vehicleBase);
				break;
			}
			case 4:	// Orange
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 28;
				*(BYTE*)(vehicleBase + 0x2A1) = 28;
				Color_Changer(vehicleBase);
				break;
			}
			case 5:	// Salmon
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 24;
				*(BYTE*)(vehicleBase + 0x2A1) = 24;
				Color_Changer(vehicleBase);
				break;
			}
			case 6:	// Cherry Red
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 3;
				*(BYTE*)(vehicleBase + 0x2A1) = 3;
				Color_Changer(vehicleBase);
				break;
			}
			case 7:	// Red
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 12;
				*(BYTE*)(vehicleBase + 0x2A1) = 12;
				Color_Changer(vehicleBase);
				break;
			}
			case 8:	// Blue
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 2;
				*(BYTE*)(vehicleBase + 0x2A1) = 2;
				Color_Changer(vehicleBase);
				break;
			}
			case 9: // Bright Blue
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 7;
				*(BYTE*)(vehicleBase + 0x2A1) = 7;
				Color_Changer(vehicleBase);
				break;
			}
			case 10: // Light Blue
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 51;
				*(BYTE*)(vehicleBase + 0x2A1) = 51;
				Color_Changer(vehicleBase);
				break;
			}
			case 11: // Navy
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 50;
				*(BYTE*)(vehicleBase + 0x2A1) = 50;
				Color_Changer(vehicleBase);
				break;
			}
			case 12: // Teal
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 56;
				*(BYTE*)(vehicleBase + 0x2A1) = 56;
				Color_Changer(vehicleBase);
				break;
			}
			case 13: // Teal 2
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 58;
				*(BYTE*)(vehicleBase + 0x2A1) = 58;
				Color_Changer(vehicleBase);
				break;
			}
			case 14: // Grey
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 74;
				*(BYTE*)(vehicleBase + 0x2A1) = 74;
				Color_Changer(vehicleBase);
				break;
			}
			case 15: // Black
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 70;
				*(BYTE*)(vehicleBase + 0x2A1) = 70;
				Color_Changer(vehicleBase);
				break;
			}
			case 16: // White
			{
				*(BYTE*)(vehicleBase + 0x2A0) = 1;
				*(BYTE*)(vehicleBase + 0x2A1) = 1;
				Color_Changer(vehicleBase);
				break;
			}
		}
	}
}

struct unknownStruct
{
	unsigned long field1_ = 0x34EE26;
	unsigned long field2_ = 0;
	unsigned char field3_ = 2;
	unsigned char field4_ = 0;
	unsigned char field5_ = 0;
	unsigned char field6_ = 0;
	unsigned long field7_ = 0xFFFFFFFF;
};

// Vehicle Material Color Changer
typedef void(__fastcall* _Material_Color_Changer)(uintptr_t material, const unknownStruct& a2, const ImVec4& rgba);
_Material_Color_Changer Material_Color_Changer;

enum VEHICLES {
	LANDSTALKER = 90,
	IDAHO,
	STINGER,
	LINERUNNER,
	PERENNIAL,
	SENTINEL,
	PATRIOT,
	FIRE_TRUCK,
	TRASHMASTER,
	STRETCH,
	MANANA,
	INFERNUS,
	BLISTA,
	PONY,
	MULE,
	CHEETAH,
	AMBULANCE,
	FBI_CAR,
	MOONBEAM,
	ESPERANTO,
	TAXI,
	KURUMA,
	BOBCAT,
	MR_WHOOPEE,
	BF_INJECTION,
	MANANA_CORPSE,
	POLICE,
	ENFORCER,
	SECURICAR,
	BANSHEE,
	PREDATOR,
	BUS,
	RHINO,
	BARRACKS_OL,
	TRAIN,
	POLICE_HELICOPTER,
	DODO,
	COACH,
	CABBIE,
	STALLION,
	RUMPO,
	RC_BANDIT,
	BELLYUP,
	MR_WONGS,
	MAFIA_SENTINEL,
	YARDIE_LOBO,
	YAKUZA_STINGER,
	DIABLO_STALLION,
	CARTEL_CRUISER,
	HOODS_RUMPO_XL,
	AIR_TRAIN,
	DEAD_DODO,
	SPEEDER,
	REEFER,
	PANLANTIC,
	FLATBED,
	YANKEE,
	ESCAPE,
	BORGNINE_TAXI,
	TOYZ_VAN,
	GHOST,
};

static int vehicleEnumMap[] = {
	VEHICLES::LANDSTALKER, VEHICLES::IDAHO, VEHICLES::STINGER, VEHICLES::LINERUNNER, VEHICLES::PERENNIAL, 
	VEHICLES::SENTINEL, VEHICLES::PATRIOT, VEHICLES::FIRE_TRUCK, VEHICLES::TRASHMASTER, VEHICLES::STRETCH,
	VEHICLES::MANANA, VEHICLES::INFERNUS, VEHICLES::BLISTA, VEHICLES::PONY, VEHICLES::MULE, VEHICLES::CHEETAH,
	VEHICLES::AMBULANCE, VEHICLES::FBI_CAR, VEHICLES::MOONBEAM, VEHICLES::ESPERANTO, VEHICLES::TAXI, 
	VEHICLES::KURUMA, VEHICLES::BOBCAT, VEHICLES::MR_WHOOPEE, VEHICLES::BF_INJECTION, VEHICLES::MANANA_CORPSE,
	VEHICLES::POLICE, VEHICLES::ENFORCER, VEHICLES::SECURICAR, VEHICLES::BANSHEE, VEHICLES::PREDATOR, VEHICLES::BUS,
	VEHICLES::RHINO, VEHICLES::BARRACKS_OL, VEHICLES::TRAIN, VEHICLES::POLICE_HELICOPTER, VEHICLES::DODO,
	VEHICLES::COACH, VEHICLES::CABBIE, VEHICLES::STALLION, VEHICLES::RUMPO, VEHICLES::RC_BANDIT, 
	VEHICLES::BELLYUP, VEHICLES::MR_WONGS, VEHICLES::MAFIA_SENTINEL, VEHICLES::YARDIE_LOBO, 
	VEHICLES::YAKUZA_STINGER, VEHICLES::DIABLO_STALLION, VEHICLES::CARTEL_CRUISER, VEHICLES::HOODS_RUMPO_XL, 
	VEHICLES::AIR_TRAIN, VEHICLES::DEAD_DODO, VEHICLES::SPEEDER, VEHICLES::REEFER, VEHICLES::PANLANTIC, 
	VEHICLES::FLATBED, VEHICLES::YANKEE, VEHICLES::ESCAPE, VEHICLES::BORGNINE_TAXI, VEHICLES::TOYZ_VAN,
	VEHICLES::GHOST
};  // this is not needed after i added the police car because i made this before the list became sequential.


// Request Model
typedef void(__fastcall* _Request_Model)(int modelID, int a2, int a3);
_Request_Model Request_Model;
// Get Resource Pointer
//typedef uintptr_t(__thiscall* _Resource_Ptr)(uintptr_t a1);
//_Resource_Ptr Resource_Ptr;
// Load Requested Model
//typedef void(__fastcall* _Load_Requested_Model)(uintptr_t a1, bool a2);
//_Load_Requested_Model Load_Requested_Model;
// Load All Models Now
typedef void(__fastcall* _Load_Model_Now)();
_Load_Model_Now Load_Model_Now;
// Mark Model As No Longer Needed
//typedef void(__fastcall* _Destroy_Model)(int modelID);
//_Destroy_Model Destroy_Model;

	// call vehicle spawn functions //
// Get Vehicle Pointer
typedef uintptr_t(__fastcall* _Get_Vehicle_Pointer)();
_Get_Vehicle_Pointer Get_Vehicle_Pointer;
// Init_Vehicle_Model
typedef void(__thiscall* _Init_Vehicle_Model)(uintptr_t veh);
_Init_Vehicle_Model Init_Vehicle_Model;
// Vehicle Model Stuff
//typedef void(__thiscall* _Vehicle_Model_Stuff)(uintptr_t veh_model);
//_Vehicle_Model_Stuff Vehicle_Model_Stuff;
// Vehicle Model Stuff 2
//typedef void(__fastcall* _Vehicle_Model_Stuff2)(uintptr_t veh_model, float transparency);
//_Vehicle_Model_Stuff2 Vehicle_Model_Stuff2;
// Init Vehicle Physics
typedef void(__fastcall* _Init_Vehicle_Physics)(uintptr_t veh);
_Init_Vehicle_Physics Init_Vehicle_Physics;
	// call car & plane spawn functions //
// Init CVehicle
typedef uintptr_t(__fastcall* _Init_CVehicle)(uintptr_t vehpointer, VEHICLES modelID, BYTE a3);  // a3 by default is 1
_Init_CVehicle Init_CVehicle;
// Update_CVehicle_Transform
typedef void(__fastcall* _Update_CVehicle_Transform)(uintptr_t veh_transform, float x_angle, float y_angle, float z_angle);
_Update_CVehicle_Transform Update_CVehicle_Transform;
	// call boat spawn functions //
// Init CBoat
typedef uintptr_t(__fastcall* _Init_CBoat)(uintptr_t vehpointer, VEHICLES modelID, BYTE a3);  // a3 for boats by default is 2
_Init_CBoat Init_CBoat;
// Update CBoat Transform
typedef void(__fastcall* _Update_CBoat_Transform)(uintptr_t veh_pos, uintptr_t veh);
_Update_CBoat_Transform Update_CBoat_Transform;
	
enum VEHICLE_TYPE
{
	MOBILE_VEHICLE,
	BOAT,
};

class Vector3
{
public:
	float X, Y, Z;

	Vector3(float x, float y, float z)
	{
		X = x;
		Y = y;
		Z = z;
	}
};

bool Can_Spawn_Vehicle()
{
	int counter = 0;
	uintptr_t vehPool = *(uintptr_t*)(moduleBase + 0x53D74A8);
	uintptr_t vehExists = *(uintptr_t*)(vehPool + 0x8);
	int poolsize = *(int*)(vehPool + 0x10);

	for (int i = 0; i < poolsize; ++i)
	{
		if ((*(BYTE*)(vehExists + i) & 0x80) == 0)
			counter++;
	}

	// If all slots are occupied, return false
	if (counter >= poolsize)
		return false;

	return true;
}

void Create_Vehicle(VEHICLES vehicle)
{
	uintptr_t XVec_Ptr = mem::FindAddress(moduleBase + 0x4D9F888, { });
	uintptr_t YVec_Ptr = mem::FindAddress(moduleBase + 0x4D9F88C, { });
	uintptr_t player = Get_Player_Object();

	if (player && XVec_Ptr && YVec_Ptr)
	{
		float Cam_XVec = *(float*)(XVec_Ptr);
		float Cam_YVec = *(float*)(YVec_Ptr);

		Vector3 playerPos = *(Vector3*)((uintptr_t)player + 0x38);
		/*uintptr_t re_ptr = *reinterpret_cast<uintptr_t*>(moduleBase + 0x5318688);*/

		if (Can_Spawn_Vehicle())
		{
			Request_Model(vehicle, 1, 0);
			/*Load_Requested_Model(Resource_Ptr(re_ptr), true);*/
			Load_Model_Now();
			//Destroy_Model(vehicle);

			uintptr_t vehicle_info = *(uintptr_t*)(moduleBase + static_cast<long long>(vehicle) * 8 + 0x05053810);
			if (vehicle_info)
			{
				VEHICLE_TYPE vehtype = *(VEHICLE_TYPE*)((uintptr_t)vehicle_info + 0x7C);
				BYTE vehtype2 = *(BYTE*)((uintptr_t)vehicle_info + 0x36);

				if (vehtype2 != 5)
				{
					if (uintptr_t veh = Get_Vehicle_Pointer())
					{
						if (Init_CVehicle(veh, vehicle, 1))
						{
							*(float*)((uintptr_t)veh + 0x38) = playerPos.X + Cam_YVec * 5.0f;
							*(float*)((uintptr_t)veh + 0x3C) = playerPos.Y + Cam_XVec * 5.0f * -1.0f;
							*(float*)((uintptr_t)veh + 0x40) = playerPos.Z + 4.0f;

							Update_CVehicle_Transform(veh, 0, 0, 3.49f);

							*(int*)((uintptr_t)veh + 0x6C) &= -217;
							*(int*)((uintptr_t)veh + 0x6C) |= 32;

							uintptr_t vehclass = *(uintptr_t*)(veh);

							Init_Vehicle_Model = (_Init_Vehicle_Model)(*(uintptr_t*)(vehclass + 0x148));
							Init_Vehicle_Model(veh);

							/*uintptr_t vehmodel = *(uintptr_t*)(veh + 0x58);
							uintptr_t vehmodel_class = *(uintptr_t*)(vehmodel);

							Vehicle_Model_Stuff = (_Vehicle_Model_Stuff)(*(uintptr_t*)(vehmodel_class + 0x670));
							Vehicle_Model_Stuff(vehmodel);
							Vehicle_Model_Stuff2(vehmodel, 3.0f);*/
							Init_Vehicle_Physics(veh);
						}
					}
				}
				else
				{
					switch (vehtype)
					{
					case MOBILE_VEHICLE:
					{
						if (uintptr_t veh = Get_Vehicle_Pointer())
						{
							if (Init_CVehicle(veh, vehicle, 1))
							{
								*(float*)((uintptr_t)veh + 0x38) = playerPos.X + Cam_YVec * 5.0f;
								*(float*)((uintptr_t)veh + 0x3C) = playerPos.Y + Cam_XVec * 5.0f * -1.0f;
								*(float*)((uintptr_t)veh + 0x40) = playerPos.Z + 4.0f;

								Update_CVehicle_Transform(veh, 0, 0, 3.49f);

								*(float*)((uintptr_t)veh + 0x38) = playerPos.X + Cam_YVec * 5.0f;
								*(float*)((uintptr_t)veh + 0x3C) = playerPos.Y + Cam_XVec * 5.0f * -1.0f;
								*(float*)((uintptr_t)veh + 0x40) = playerPos.Z + 4.0f;

								*(int*)((uintptr_t)veh + 0x6C) &= -217;
								*(int*)((uintptr_t)veh + 0x6C) |= 32;
								*(int*)((uintptr_t)veh + 0x358) = 1;

								uintptr_t vehclass = *(uintptr_t*)(veh);

								Init_Vehicle_Model = (_Init_Vehicle_Model)(*(uintptr_t*)(vehclass + 0x148));
								Init_Vehicle_Model(veh);

								/*uintptr_t vehmodel = *(uintptr_t*)(veh + 0x58);
								uintptr_t vehmodel_class = *(uintptr_t*)(vehmodel);

								Vehicle_Model_Stuff = (_Vehicle_Model_Stuff)(*(uintptr_t*)(vehmodel_class + 0x670));
								Vehicle_Model_Stuff(vehmodel);
								Vehicle_Model_Stuff2(vehmodel, 3.0f);*/
								Init_Vehicle_Physics(veh);
							}
						}
					}
					break;
					case BOAT:
					{
						if (uintptr_t veh = Get_Vehicle_Pointer())
						{
							if (Init_CBoat(veh, vehicle, 2))
							{
								*(float*)((uintptr_t)veh + 0x38) = playerPos.X + Cam_YVec * 5.0f;
								*(float*)((uintptr_t)veh + 0x3C) = playerPos.Y + Cam_XVec * 5.0f * -1.0f;
								*(float*)((uintptr_t)veh + 0x40) = playerPos.Z + 4.0f;

								Update_CBoat_Transform(veh, veh);

								*(float*)((uintptr_t)veh + 0x38) = playerPos.X + Cam_YVec * 5.0f;
								*(float*)((uintptr_t)veh + 0x3C) = playerPos.Y + Cam_XVec * 5.0f * -1.0f;
								*(float*)((uintptr_t)veh + 0x40) = playerPos.Z + 4.0f;

								*(int*)((uintptr_t)veh + 0x6C) &= -217;
								*(int*)((uintptr_t)veh + 0x6C) |= 32;
								*(BYTE*)((uintptr_t)veh + 0x324) = 1;
								*(BYTE*)((uintptr_t)veh + 0x325) &= -9;
								*(WORD*)((uintptr_t)veh + 0x236) = 0;
								*(float*)((uintptr_t)veh + 0x23C) = 20.00f;
								*(BYTE*)((uintptr_t)veh + 0x240) = 20;

								uintptr_t vehclass = *(uintptr_t*)(veh);

								Init_Vehicle_Model = (_Init_Vehicle_Model)(*(uintptr_t*)(vehclass + 0x148));
								Init_Vehicle_Model(veh);

								/*uintptr_t vehmodel = *(uintptr_t*)(veh + 0x58);
								uintptr_t vehmodel_class = *(uintptr_t*)(vehmodel);

								Vehicle_Model_Stuff = (_Vehicle_Model_Stuff)(*(uintptr_t*)(vehmodel_class + 0x670));
								Vehicle_Model_Stuff(vehmodel);
								Vehicle_Model_Stuff2(vehmodel, 3.0f);*/
								Init_Vehicle_Physics(veh);
							}
						}
					}
					break;
					}
				}
			}
		}
	}
}

enum WEAPONS
{
	UNARMED,
	BASEBALLBAT,
	COLT45, 
	UZI, 
	SHOTGUN,
	AK47,
	M16,
	SNIPERRIFLE, 
	ROCKETLAUNCHER, 
	FLAMETHROWER, 
	MOLOTOV, 
	GRENADE,
	DETONATOR
};

// Give Weapon
typedef void(__fastcall* _Give_Weapon)(uintptr_t ped, WEAPONS ID, int ammo);
_Give_Weapon Give_Weapon;

void Grant_Player_Weapon(WEAPONS weapon)  // grants each individual weapon
{
	uintptr_t playerObj = Get_Player_Object();  // player only gameObject
	//uintptr_t re_ptr = *reinterpret_cast<uintptr_t*>(moduleBase + 0x5318688);

	//if (playerObj && re_ptr)
	if (playerObj)
	{
		switch (weapon)
		{
		case UNARMED:
			//Request_Model(0, 1, 0);
			//Load_Requested_Model(Resource_Ptr(re_ptr), true);
			//Load_Model_Now(re_ptr);
			Give_Weapon(playerObj, UNARMED, 1);
			break;
		case BASEBALLBAT:
			//Request_Model(172, 1, 0);
			//Load_Requested_Model(Resource_Ptr(re_ptr), true);
			//Load_Model_Now(re_ptr);
			Give_Weapon(playerObj, BASEBALLBAT, 1);
			//Destroy_Model(172);
			break;
		case COLT45:
			Give_Weapon(playerObj, COLT45, 100);
			break;
		case UZI:
			Give_Weapon(playerObj, UZI, 100);
			break;
		case SHOTGUN:
			Give_Weapon(playerObj, SHOTGUN, 20);
			break;
		case AK47:
			Give_Weapon(playerObj, AK47, 200);
			break;
		case M16:
			Give_Weapon(playerObj, M16, 200);
			break;
		case SNIPERRIFLE:
			Give_Weapon(playerObj, SNIPERRIFLE, 5);
			break;
		case ROCKETLAUNCHER:
			Give_Weapon(playerObj, ROCKETLAUNCHER, 5);
			break;
		case FLAMETHROWER:
			Give_Weapon(playerObj, FLAMETHROWER, 200);
			break;
		case MOLOTOV:
			Give_Weapon(playerObj, MOLOTOV, 5);
			break;
		case GRENADE:
			Give_Weapon(playerObj, GRENADE, 5);
			break;
		case DETONATOR:
			Give_Weapon(playerObj, DETONATOR, 1);
			break;
		default:
			break;
		}
	}
}

void Grant_All_Weapons()
{
	uintptr_t playerObj = Get_Player_Object();  // player only gameObject
		
	if (playerObj)
	{
		Give_Weapon(playerObj, WEAPONS::BASEBALLBAT, 1);
		Give_Weapon(playerObj, WEAPONS::COLT45, 100);
		Give_Weapon(playerObj, WEAPONS::UZI, 100);
		Give_Weapon(playerObj, WEAPONS::SHOTGUN, 20);
		Give_Weapon(playerObj, WEAPONS::AK47, 200);
		Give_Weapon(playerObj, WEAPONS::M16, 200);
		Give_Weapon(playerObj, WEAPONS::SNIPERRIFLE, 5);
		Give_Weapon(playerObj, WEAPONS::ROCKETLAUNCHER, 5);
		Give_Weapon(playerObj, WEAPONS::FLAMETHROWER, 200);
		Give_Weapon(playerObj, WEAPONS::MOLOTOV, 5);
		Give_Weapon(playerObj, WEAPONS::GRENADE, 5);
	}
}

void Change_Weather(int selectedItem3)
{
	int* weather_ptr1 = reinterpret_cast<int*>(moduleBase + 0x505F394);
	int* weather_ptr2 = reinterpret_cast<int*>(moduleBase + 0x5086238);
	int* weather_ptr3 = reinterpret_cast<int*>(moduleBase + 0x5086234);
		
	if (weather_ptr1 && weather_ptr2 && weather_ptr3)
	{
		switch (selectedItem3)
		{
		case 0:  // Clear
			*weather_ptr1 = 0;
			*weather_ptr2 = 0;
			*weather_ptr3 = 0;
			break;
		case 1:  // Rainy
			*weather_ptr1 = 2;
			*weather_ptr2 = 2;
			*weather_ptr3 = 2;
			break;
		case 2:  // Foggy
			*weather_ptr1 = 3;
			*weather_ptr2 = 3;
			*weather_ptr3 = 3;
			break;
		}
	}
}

//HWND Get_Game_HWND()
//{
//	HWND hwnd_ret = *(HWND*)((uintptr_t)moduleBase + 0x535D920);
//	if (hwnd_ret)
//	{
//		hwnd_ret = *(HWND*)((uintptr_t)hwnd_ret + 0x180);
//		if (hwnd_ret)
//		{
//			hwnd_ret = *(HWND*)((uintptr_t)hwnd_ret + 0x0);
//			hwnd_ret = *(HWND*)((uintptr_t)hwnd_ret + 0x928);
//			return hwnd_ret;
//		}
//	}
//	return NULL;
//}

// Setup | Hook into rendering process of DirectX | Retrieve function pointer to 'present' function which is used for DirectX apps
typedef long(__stdcall* present)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT(__stdcall* ResizeBuffers)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT); //New
present p_present;
present p_present_target;
ResizeBuffers p_resizebuffers; //New
ResizeBuffers p_resizebuffers_target; //New
HWND window = NULL;
bool get_present_pointer()
{
	// ASI loading can happen before the game has a foreground window.
	// Use an owned, hidden window only to discover the DXGI implementation.
	WNDCLASSEXW probeClass{};
	probeClass.cbSize = sizeof(probeClass);
	probeClass.lpfnWndProc = DefWindowProcW;
	probeClass.hInstance = dll_handle;
	probeClass.lpszClassName = L"ImGuiTrainer_DX11Probe";
	if (!TRAINER_LOG_WIN32("RegisterClassExW", RegisterClassExW(&probeClass)))
		return false;

	HWND probeWindow = TRAINER_LOG_WIN32("CreateWindowExW", CreateWindowExW(0, probeClass.lpszClassName, L"",
		WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, dll_handle, nullptr));
	if (!probeWindow)
	{
		UnregisterClassW(probeClass.lpszClassName, dll_handle);
		return false;
	}

	DXGI_SWAP_CHAIN_DESC sd{};
	sd.BufferCount = 2;
	sd.BufferDesc.Width = 100;
	sd.BufferDesc.Height = 100;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow = probeWindow;
	sd.SampleDesc.Count = 1;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	TrainerLog::Window(sd.OutputWindow, "DX11 discovery window", false);

	IDXGISwapChain* swap_chain = nullptr;
	ID3D11Device* device = nullptr;
	const D3D_FEATURE_LEVEL feature_levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
	const HRESULT result = TRAINER_LOG_STATUS("D3D11CreateDeviceAndSwapChain", D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE,
		nullptr, 0, feature_levels, 2, D3D11_SDK_VERSION, &sd, &swap_chain, &device,
		nullptr, nullptr));
	const bool ready = SUCCEEDED(result) && swap_chain && device;
	if (ready)
	{
		void** p_vtable = *reinterpret_cast<void***>(swap_chain);
		p_present_target = reinterpret_cast<present>(p_vtable[8]);
		p_resizebuffers_target = reinterpret_cast<ResizeBuffers>(p_vtable[13]);
	}
	if (swap_chain) swap_chain->Release();
	if (device) device->Release();
	DestroyWindow(probeWindow);
	UnregisterClassW(probeClass.lpszClassName, dll_handle);
	return ready;
}

void SetupGameHooks()
{
    TrainerLog::Write("Installing existing game hooks.");
    TrainerLog::Flush();
	// Godmode cheat hook
	uintptr_t module_address0 = moduleBase + 0x10F7020;
	JumpBack0 = module_address0 + 14; // Address + length
	TRAINER_LOG_BOOL("Far_Hook Godmode", Far_Hook((void*)module_address0, (void*)Godmode, 14));
	
	// Super Damage / One Hit Kill cheat hook
	uintptr_t module_address1 = moduleBase + 0x10F702E;
	JumpBack1 = module_address1 + 16; // Address + length
	TRAINER_LOG_BOOL("Far_Hook OneHitKill", Far_Hook((void*)module_address1, (void*)OneHitKill, 16));
	
	// Infinite Ammo cheat hook
	uintptr_t module_address2 = moduleBase + 0x117DA72;
	JumpBack2 = module_address2 + 14; // Address + length
	TRAINER_LOG_BOOL("Far_Hook InfiniteAmmo", Far_Hook((void*)module_address2, (void*)InfiniteAmmo, 14));

	// Wanted Level (top of function) cheat hook
	uintptr_t module_address3 = moduleBase + 0x10A71F0;
	JumpBack3 = module_address3 + 14; // Address + length
	TRAINER_LOG_BOOL("Far_Hook wanted1", Far_Hook((void*)module_address3, (void*)wanted1, 14));
	// Wanted level function call
	Wanted_Level = (_Wanted_Level)(moduleBase + 0x10A7330);
	
	// get Waypoints cheat hook
	uintptr_t module_address4 = moduleBase + 0x10B91EF;
	JumpBack4 = module_address4 + 14; // Address + length
	TRAINER_LOG_BOOL("Far_Hook Waypoints", Far_Hook((void*)module_address4, (void*)Waypoints, 14));

	// Freeze Mission Timer cheat hook
	uintptr_t module_address5 = moduleBase + 0x10804F5;
	JumpBack5 = module_address5 + 16; // Address + length
	TRAINER_LOG_BOOL("Far_Hook MissionTimer", Far_Hook((void*)module_address5, (void*)MissionTimer, 16));

	// Free Mouse Cursor hook
	uintptr_t module_address6 = moduleBase + 0x1B698F0;
	JumpBack6 = module_address6 + 15; // Address + length
	TRAINER_LOG_BOOL("Far_Hook FreeCursor", Far_Hook((void*)module_address6, (void*)FreeCursor, 15));
	
	// Freeze Rotation (top of function) hook
	uintptr_t module_address7 = moduleBase + 0x1090DA0;
	JumpBack7 = module_address7 + 17; // Address + length
	TRAINER_LOG_BOOL("Far_Hook VehicleFlyRotation", Far_Hook((void*)module_address7, (void*)VehicleFlyRotation, 17));
		
	// Pickup Coords (Hidden packages, rampage, bribes etc.)
	uintptr_t module_address9 = moduleBase + 0x10A3A12;
	JumpBack9 = module_address9 + 21; // Address + length
	TRAINER_LOG_BOOL("Far_Hook PickupCoords", Far_Hook((void*)module_address9, (void*)PickupCoords, 21));

	// for calling functions from the Main Thread (this is the function accessing health every frame)
	/*uintptr_t module_address8 = moduleBase + 0x31D98F0;
	JumpBack8 = module_address8 + 19;
	Far_Hook((void*)module_address8, (void*)MainThread, 19);*/

	// Main Thread call (health access function)
	uintptr_t module_address8 = moduleBase + 0x10CCCB0;
	JumpBack8 = module_address8 + 14;
	TRAINER_LOG_BOOL("Far_Hook MainThread3", Far_Hook((void*)module_address8, (void*)MainThread3, 14));

	// Repair Vehicle function call
	Fix_Vehicle = (_Fix_Vehicle)(moduleBase + 0x115B320);
	// Vehicle Color Changer call
	Color_Changer = (_Color_Changer)(moduleBase + 0x1175520);
	// Vehicle Material Color Changer call
	Material_Color_Changer = (_Material_Color_Changer)(moduleBase + 0x313A330);
	
	// Request Model call
	Request_Model = (_Request_Model)(moduleBase + 0x112D440);
	// Get Resource Pointer
	/*uintptr_t func1 = *(uintptr_t*)(moduleBase + 0x03FD4F90 + 0x158);
	Resource_Ptr = (_Resource_Ptr)(func1);*/
	// Load Requested Model call
	/*Load_Requested_Model = (_Load_Requested_Model)(moduleBase + 0x3412F30);*/
	// Load All Models Now call
	Load_Model_Now = (_Load_Model_Now)(moduleBase + 0x112EBD0);
	// Mark Model As No Longer Needed call
	/*Destroy_Model = (_Destroy_Model)(moduleBase + 0x1076420);*/

		// call vehicle spawn functions //
	// get vehicle pointer
	Get_Vehicle_Pointer = (_Get_Vehicle_Pointer)(moduleBase + 0x1171000);
	// Init_Vehicle_Model
	Init_Vehicle_Model = (_Init_Vehicle_Model)(moduleBase + 0);
	// Vehicle Model Stuff
	/*Vehicle_Model_Stuff = (_Vehicle_Model_Stuff)(moduleBase + 0);*/
	// Vehicle Model Stuff 2
	/*Vehicle_Model_Stuff2 = (_Vehicle_Model_Stuff2)(moduleBase + 0xAA8120);*/
	// Init Vehicle Physics
	Init_Vehicle_Physics = (_Init_Vehicle_Physics)(moduleBase + 0x10A8160);
		// Car & Plane //
	// Init CVehicle
	Init_CVehicle = (_Init_CVehicle)(moduleBase + 0x114EB90);
	// Update_CVehicle_Transform
	Update_CVehicle_Transform = (_Update_CVehicle_Transform)(moduleBase + 0x10195D0);
		// Boat //
	// Init CBoat
	Init_CBoat = (_Init_CBoat)(moduleBase + 0x115E6C0);
	// Update CBoat Transform
	Update_CBoat_Transform = (_Update_CBoat_Transform)(moduleBase + 0x104F2A0);
		
	// Give Weapon call
	Give_Weapon = (_Give_Weapon)(moduleBase + 0x10D5B00);

	//window = Get_Game_HWND();
}

// ImGui event handling | message handling | allows interaction with the window's message loop
WNDPROC oWndProc;
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT __stdcall WndProc(const HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	static bool ctrlKeyPressed = false;
	static bool F2Pressed = false;
	static bool F3Pressed = false;
	static bool F4Pressed = false;
	static bool F5Pressed = false;

	/*if (ShowMenu == WM_KEYDOWN)
	{
		if (wParam == VK_INSERT)
		{
			ShowMenu = !ShowMenu;
		}
	}*/

	ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam);
	LRESULT captureResult = 0;
	if (TrainerInputCapture::FilterWindowMessage(ShowMenu, hWnd, uMsg, wParam, lParam, captureResult))
	    return captureResult;

	if (ShowMenu)
	{
		switch (uMsg)
		{
			case WM_KEYDOWN:
			{
				return 0;
			}

			case WM_LBUTTONDOWN:
			{
				return 0;
			}

			case WM_LBUTTONUP:
			{
				return 0;
			}

			case WM_LBUTTONDBLCLK:
			{
				return 0;
			}

			case WM_RBUTTONDOWN:
			{
				return 0;
			}

			case WM_RBUTTONUP:
			{
				return 0;
			}

			case WM_RBUTTONDBLCLK:
			{
				return 0;
			}

			case WM_MOUSEWHEEL:
			{
				return 0;
			}

			case WM_MOUSEMOVE:
			{
				return 0;
			}

			case WM_INPUT:
			{
				return 0;
			}
		}
	}
	else
	{
		switch (uMsg)
		{
			case WM_KEYDOWN:
			{
				if (wParam == VK_CONTROL)
				{
					ctrlKeyPressed = true;
				}
				else if (ctrlKeyPressed)
				{
					if (wParam == VK_F2)
					{
						SaveLocation();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					else if (wParam == VK_F3)
					{
						LoadLocation();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					else if (wParam == VK_F4)
					{
						UndoLocation();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					else if (wParam == VK_F5)
					{
						WaypointTeleport();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
				}
			}
			break;

			case WM_KEYUP:
			{
				if (wParam == VK_CONTROL)
				{
					ctrlKeyPressed = false;
				}
				else if (wParam == VK_F2)
				{
					F2Pressed = false;
				}
				else if (wParam == VK_F3)
				{
					F3Pressed = false;
				}
				else if (wParam == VK_F4)
				{
					F4Pressed = false;
				}
				else if (wParam == VK_F5)
				{
					F5Pressed = false;
				}
				break;
			}
		}
	}

	const auto result = CallWindowProc(oWndProc, hWnd, uMsg, wParam, lParam);
	return result;
}

//void InputHandler()
//{
//	for (int i = 0; i < 5; i++) {
//		ImGui::GetIO().MouseDown[i] = false;
//	}
//
//	int Button = -1;
//	if (GetAsyncKeyState(VK_LBUTTON)) {
//		Button = 0;
//	}
//
//	if (Button != -1) {
//		ImGui::GetIO().MouseDown[Button] = true;
//	}
//}

// to align ImGui text
void align_text(const char* text, float width_avail, float padding = 0)
{
	ImVec2 size = ImGui::CalcTextSize(text);
	ImGui::SameLine(((width_avail / 1.1f) - (size.x / 1.1f)) + padding);
	ImGui::Text(text);
}

static void HelpMarker(const char* desc)
{
	ImGui::TextDisabled("(?)");
	if (ImGui::BeginItemTooltip())
	{
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted(desc);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
}

void PlayToggleSound(bool toggle)
{
	if (toggle)
		PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
	else
		PlaySoundA(MAKEINTRESOURCEA(101), dll_handle, SND_RESOURCE | SND_ASYNC);
}

static FontManager fontManager(nameFont, nameFontSize);

WEAPONS weapontogive = UNARMED;
int giveweapon_counter{};
int giveweapon_counter2{};

VEHICLES vehicletospawn = LANDSTALKER;
int spawnvehicle_counter{};

int selected_veh_color{};
int veh_colorchange_counter{};

int primary_material_counter{};
int secondary_material_counter{};
__declspec(align(32)) ImVec4 primary_color(0, 0, 0, 0);
__declspec(align(32)) ImVec4 secondary_color(0, 0, 0, 0);

void OrderStuff()
{
	if (Detach_ImGui)
	{
		ReleaseFlightGravity(playerFlightGravity);
		ResetControllerVehicleFlight();
		flightCleanupComplete.store(true);
		return;
	}
	static ULONGLONG lastFlightUpdate = 0;
	const ULONGLONG flightNow = GetTickCount64();
	if (flightNow - lastFlightUpdate >= 8)
	{
		lastFlightUpdate = flightNow;
		if (!pFly_Flag)
		{
			ReleaseFlightGravity(playerFlightGravity);
		}
		VehicleSpeed_Function();
		if (vFly_Flag) VehicleFly_Function();
		else ResetControllerVehicleFlight();
	}

	if (giveweapon_counter > 0)
	{
		Grant_Player_Weapon(weapontogive);  // give individual weapon
		giveweapon_counter--;
	}

	if (giveweapon_counter2 > 0)
	{
		Grant_All_Weapons();
		giveweapon_counter2--;
	}

	if (spawnvehicle_counter > 0)
	{
		Create_Vehicle(vehicletospawn);
		spawnvehicle_counter--;
	}

	if (veh_colorchange_counter > 0)
	{
		Change_VehicleColor(selected_veh_color);
		veh_colorchange_counter--;
	}

	uintptr_t vehicleBase_Ptr = mem::FindAddress(moduleBase + 0x516DF08, { });

	if (vehicleBase_Ptr && primary_material_counter > 0)
	{
		uintptr_t vehicleBase = *(uintptr_t*)(vehicleBase_Ptr);

		if (vehicleBase)
		{
			uintptr_t material = *(uintptr_t*)(vehicleBase + 0x58);
			material = *(uintptr_t*)(material + 0x2D0);
			if (material)
			{
				material = *(uintptr_t*)(material + 0x0);
				if (material)
				{
					uintptr_t material_xF0 = *(uintptr_t*)(material + 0xF0);
					unsigned long value = *(unsigned long*)((uintptr_t)material_xF0);
					__declspec(align(32))
						unknownStruct unkstruct_ = {};
					unkstruct_.field1_ = value;
					Material_Color_Changer(material, unkstruct_, primary_color);
				}
			}
		}
		primary_material_counter--;
	}

	if (vehicleBase_Ptr && secondary_material_counter > 0)
	{
		uintptr_t vehicleBase = *(uintptr_t*)(vehicleBase_Ptr);

		if (vehicleBase)
		{
			uintptr_t material = *(uintptr_t*)(vehicleBase + 0x58);
			material = *(uintptr_t*)(material + 0x2D0 + 2 * 8);
			if (material)
			{
				material = *(uintptr_t*)(material + 0x0);
				if (material)
				{
					uintptr_t material_xF0 = *(uintptr_t*)(material + 0xF0);
					unsigned long value = *(unsigned long*)((uintptr_t)material_xF0);
					__declspec(align(32))
						unknownStruct unkstruct_ = {};
					unkstruct_.field1_ = value;
					Material_Color_Changer(material, unkstruct_, secondary_color);
				}
			}
		}
		secondary_material_counter--;
	}
}

// Prepares for rendering | initializes ImGui | intercept rendering calls, handle ImGui rendering
bool init = false;
//HWND window = NULL;
ID3D11Device* p_device = NULL;
ID3D11DeviceContext* p_context = NULL;
ID3D11RenderTargetView* mainRenderTargetView = NULL;
static long __stdcall detour_present(IDXGISwapChain* p_swap_chain, UINT sync_interval, UINT flags)
{
    TrainerLog::Callback();
	if (flags & DXGI_PRESENT_TEST)
		return TRAINER_LOG_STATUS("Original Present", p_present(p_swap_chain, sync_interval, flags));

	if (!init)
	{
		if (SUCCEEDED(TRAINER_LOG_STATUS("p_swap_chain->GetDevice", p_swap_chain->GetDevice(__uuidof(ID3D11Device), (void**)&p_device))))
		{
			p_device->GetImmediateContext(&p_context);
			DXGI_SWAP_CHAIN_DESC sd{};
			DWORD windowProcess = 0;
			const HRESULT descResult = TRAINER_LOG_STATUS("p_swap_chain->GetDesc", p_swap_chain->GetDesc(&sd));
			if (SUCCEEDED(descResult)) GetWindowThreadProcessId(sd.OutputWindow, &windowProcess);
			if (FAILED(descResult) || !IsWindow(sd.OutputWindow) || windowProcess != GetCurrentProcessId())
			{
				if (p_context) { p_context->Release(); p_context = nullptr; }
				p_device->Release(); p_device = nullptr;
				return TRAINER_LOG_STATUS("Original Present", p_present(p_swap_chain, sync_interval, flags));
			}
			window = sd.OutputWindow;
			TrainerLog::Window(window);
			oWndProc = (WNDPROC)TRAINER_LOG_WIN32("SetWindowLongPtr", SetWindowLongPtr(window, GWLP_WNDPROC, (LONG_PTR)WndProc));
			ImGui::CreateContext();
			ImGuiIO& io = ImGui::GetIO();
			fontManager.LoadFont(io);
			io.ConfigFlags = ImGuiConfigFlags_NoMouseCursorChange | ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
			TRAINER_LOG_BOOL("ImGui_ImplWin32_Init", ImGui_ImplWin32_Init(window));
			TRAINER_LOG_BOOL("ImGui_ImplDX11_Init", ImGui_ImplDX11_Init(p_device, p_context));
			init = true;
			TrainerLog::Write("ImGui renderer initialization completed; window valid=%s.", IsWindow(window) ? "yes" : "no");
			TrainerLog::Flush();
		}
		else
			return TRAINER_LOG_STATUS("Original Present", p_present(p_swap_chain, sync_interval, flags));
	}
	
	// Hotkeys //
	if (GetAsyncKeyState(VK_INSERT) & 0x8000) {
		if (!insertLast) {
			ShowMenu = !ShowMenu;
			TrainerLog::Menu(ShowMenu);
			insertLast = true;
		}
	}
	else {
		insertLast = false;
	}
		
	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD0) & 0x8000) {
			if (!num0Last) {
				godmode_Flag = !godmode_Flag;  // Godmode hotkey

				PlayToggleSound(godmode_Flag);
				num0Last = true;
			}
		}
		else {
			num0Last = false;
		}
	}
	else {
		num0Last = false;
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD1) & 0x8000) {
			if (!num1Last) {
				ohk_Flag = !ohk_Flag;  // Super Damage / One Hit Kill hotkey

				PlayToggleSound(ohk_Flag);
				num1Last = true;
			}
		}
		else {
			num1Last = false;
		}
	}
	else {
		num1Last = false;
	}

	if (stamina_Flag)
	{
		uintptr_t stamina_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7BC });
		uintptr_t max_stamina_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7C0 });
		if (stamina_ptr && max_stamina_ptr)  // check if null ptr
		{
			*(float*)((uintptr_t)stamina_ptr) = *(float*)max_stamina_ptr;
		}
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD2) & 0x8000) {
			if (!num2Last) {
				uintptr_t stamina_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7BC });
				if (stamina_ptr)  // check if null ptr
				{
					staminaValue = *(float*)((uintptr_t)stamina_ptr);
				}

				stamina_Flag = !stamina_Flag;  // Infinite Stamina hotkey

				PlayToggleSound(stamina_Flag);
				num2Last = true;
			}
		}
		else {
			num2Last = false;
		}
	}
	else {
		num2Last = false;
	}
		
	if (wanted_Flag)  // used to freeze wanted
	{
		uintptr_t wanted_level_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8, 0x18 });  // Wanted Level stars
		uintptr_t chaos_meter_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8, 0x0 });  // Chaos Meter
		if (wanted_level_ptr && chaos_meter_ptr)  // check if null ptr
		{
			*(DWORD*)((uintptr_t)wanted_level_ptr) = wantedLevel;
			*(DWORD*)((uintptr_t)chaos_meter_ptr) = chaosLevel;
		}
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD3) & 0x8000) {
			if (!num3Last) {
				uintptr_t wanted_level_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8, 0x18 });  // Wanted Level stars
				uintptr_t chaos_meter_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8, 0x0 });  // Chaos Meter
				if (wanted_level_ptr && chaos_meter_ptr)
				{
					wantedLevel = *(DWORD*)((uintptr_t)wanted_level_ptr);
					chaosLevel = *(DWORD*)((uintptr_t)chaos_meter_ptr);
				}

				wanted_Flag = !wanted_Flag;  // Freeze Wanted Level hotkey

				PlayToggleSound(wanted_Flag);
				num3Last = true;
			}
		}
		else {
			num3Last = false;
		}
	}
	else {
		num3Last = false;
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD4) & 0x8000) {
			if (!num4Last) {
				timer1_Flag = !timer1_Flag;  // Freeze Mission Timer hotkey

				PlayToggleSound(timer1_Flag);
				num4Last = true;
			}
		}
		else {
			num4Last = false;
		}
	}
	else {
		num4Last = false;
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD5) & 0x8000) {
			if (!num5Last) {
				ammo_Flag = !ammo_Flag;  // Infinite Ammo hotkey

				PlayToggleSound(ammo_Flag);
				num5Last = true;
			}
		}
		else {
			num5Last = false;
		}
	}
	else {
		num5Last = false;
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD6) & 0x8000) {
			if (!num6Last) {
				pSpeed_Flag = !pSpeed_Flag;  // Player Speed hotkey

				PlayToggleSound(pSpeed_Flag);
				num6Last = true;
			}
		}
		else {
			num6Last = false;
		}
	}
	else {
		num6Last = false;
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD7) & 0x8000) {
			if (!num7Last) {
				vSpeed_Flag = !vSpeed_Flag;  // Vehicle Speed hotkey

				PlayToggleSound(vSpeed_Flag);
				num7Last = true;
			}
		}
		else {
			num7Last = false;
		}
	}
	else {
		num7Last = false;
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD8) & 0x8000) {
			if (!num8Last) {
				Repair_Vehicle();  // Repair Vehicle hotkey

				PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
				num8Last = true;
			}
		}
		else {
			num8Last = false;
		}
	}
	else {
		num8Last = false;
	}

	if (vehicleHP_Flag)
	{
		uintptr_t vehicleBase = *reinterpret_cast<uintptr_t*>(moduleBase + 0x516DF08);
		if (vehicleBase)
		{
			*(float*)(vehicleBase + 0x330) = 1000.0f;  // in GTA 3, there is no feature to pop vehicle tires
		}
	}

	if (!(GetAsyncKeyState(VK_MENU) & 0x8000))
	{
		if (GetAsyncKeyState(VK_NUMPAD9) & 0x8000) {
			if (!num9Last) {
				uintptr_t vehicleHP_ptr = mem::FindAddress(moduleBase + 0x516DF08, { 0x330 });
				if (vehicleHP_ptr)  // check if null ptr
				{
					vehicleHP = *(float*)((uintptr_t)vehicleHP_ptr);
				}

				vehicleHP_Flag = !vehicleHP_Flag;  // Infinite Vehicle Health hotkey

				PlayToggleSound(vehicleHP_Flag);
				num9Last = true;
			}
		}
		else {
			num9Last = false;
		}
	}
	else {
		num9Last = false;
	}
	
	if (time_Flag)
	{
		if (GetAsyncKeyState(VK_F6) & 0x8000) {
			if (!f6Last) {
				increase_Time_Of_Day();  // Increase Time hotkey

				PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
				f6Last = true;
			}
		}
		else {
			f6Last = false;
		}
		if (GetAsyncKeyState(VK_F7) & 0x8000) {
			if (!f7Last) {
				decrease_Time_Of_Day();  // Increase Time hotkey

				PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
				f7Last = true;
			}
		}
		else {
			f7Last = false;
		}
	}
	else {
		f6Last = false;
		f7Last = false;
	}



	fontManager.UpdateFont(ImGui::GetIO());
	ImGui_ImplDX11_NewFrame();
	TrainerNavigation::Configure(ShowMenu, window);
	ImGui_ImplWin32_NewFrame();
	// Refresh the actual presented buffer, including Proton/fullscreen changes.
	ID3D11Texture2D* currentBackBuffer = nullptr;
	HRESULT renderTargetResult = TRAINER_LOG_STATUS("p_swap_chain->GetBuffer", p_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D),
		reinterpret_cast<void**>(&currentBackBuffer)));
	if (FAILED(renderTargetResult) || !currentBackBuffer)
		return TRAINER_LOG_STATUS("Original Present", p_present(p_swap_chain, sync_interval, flags));

	D3D11_TEXTURE2D_DESC backBufferDesc{};
	currentBackBuffer->GetDesc(&backBufferDesc);
	renderTargetResult = TRAINER_LOG_STATUS("p_device->CreateRenderTargetView", p_device->CreateRenderTargetView(currentBackBuffer, nullptr, &mainRenderTargetView));
	currentBackBuffer->Release();
	if (FAILED(renderTargetResult) || !mainRenderTargetView)
		return TRAINER_LOG_STATUS("Original Present", p_present(p_swap_chain, sync_interval, flags));

	// Keep layout and mouse coordinates in the same space as this backbuffer.
	ImGuiIO& renderIO = ImGui::GetIO();
	const ImVec2 windowDisplaySize = renderIO.DisplaySize;
	renderIO.DisplaySize = ImVec2(static_cast<float>(backBufferDesc.Width), static_cast<float>(backBufferDesc.Height));
	renderIO.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
	if (windowDisplaySize.x > 0.0f && windowDisplaySize.y > 0.0f)
	{
		const float scaleX = renderIO.DisplaySize.x / windowDisplaySize.x;
		const float scaleY = renderIO.DisplaySize.y / windowDisplaySize.y;
		// Convert each raw Win32 event once, even when ImGui defers its processing.
		static unsigned int lastScaledMouseEvent = 0;
		for (ImGuiInputEvent& event : ImGui::GetCurrentContext()->InputEventsQueue)
		{
			if (event.Type == ImGuiInputEventType_MousePos && event.EventId > lastScaledMouseEvent)
			{
				if (event.MousePos.PosX > -FLT_MAX && event.MousePos.PosY > -FLT_MAX)
				{
					event.MousePos.PosX *= scaleX;
					event.MousePos.PosY *= scaleY;
				}
				lastScaledMouseEvent = event.EventId;
			}
		}
	}

	ImGui::NewFrame();
	if (TrainerNavigation::ShouldToggleMenu(window))
	{
	    ShowMenu = !ShowMenu;
	    TrainerLog::Menu(ShowMenu);
	}
	TrainerInputCapture::Update(ShowMenu, window);

	ImGui::GetIO().MouseDrawCursor = ShowMenu;
	if (ShowMenu == true)
	{
		ImGui::SetNextWindowSize(ImVec2(900, 850),ImGuiCond_FirstUseEver);  // sets default window size (width, height)

		const int appearanceStyleColorCount = fontManager.PushStyleColors();
		ImGuiStyle* style = &ImGui::GetStyle();
		style->WindowTitleAlign = ImVec2(0.5, 0.5);
		
		if (ImGui::Begin("Grand Theft Auto III - The Definitive Edition (ImGui Trainer)", NULL, ImGuiWindowFlags_NoCollapse))
		{
			fontManager.PushContentTextColor();

			const float scale = fontManager.GetScale();
			if (ImGui::BeginTabBar("MyTabBar"))
			{
				if (ImGui::BeginTabItem("Main"))
				{
					if (ImGui::Checkbox("Godmode", &godmode_Flag))
					{
						PlayToggleSound(godmode_Flag);
					}
					align_text("Numpad 0", ImGui::GetContentRegionAvail().x);
					
					uintptr_t health_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x430 });
					uintptr_t armor_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x434 });
					if (health_ptr && armor_ptr != NULL)
					{
						float health_value = *reinterpret_cast<float*>(health_ptr);
						float armor_value = *reinterpret_cast<float*>(armor_ptr);

						ImGui::Text("0x%llX", (unsigned long long)(health_ptr));
						ImGui::SameLine();
						ImGui::SetNextItemWidth(80.0f * scale); // Set the width to 80 pixels
						if (ImGui::InputFloat("Health", &health_value, 0.0f, 0.0f, "%.0f", ImGuiInputTextFlags_EnterReturnsTrue))
						{
							*reinterpret_cast<float*>(health_ptr) = health_value;
						}

						ImGui::Text("0x%llX", (unsigned long long)(armor_ptr));
						ImGui::SameLine();
						ImGui::SetNextItemWidth(80.0f * scale);
						if (ImGui::InputFloat("Armor", &armor_value, 0.0f, 0.0f, "%.0f", ImGuiInputTextFlags_EnterReturnsTrue))
						{
							*reinterpret_cast<float*>(armor_ptr) = armor_value;
						}
					}

					if (ImGui::Checkbox("Super Damage/One Hit Kill", &ohk_Flag))
					{
						PlayToggleSound(ohk_Flag);
					}
					align_text("Numpad 1", ImGui::GetContentRegionAvail().x);

					uintptr_t stamina_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7BC });
					if (ImGui::Checkbox("Infinite Stamina", &stamina_Flag))
					{
						if (stamina_ptr)
						{
							staminaValue = *(float*)stamina_ptr;
						}

						PlayToggleSound(stamina_Flag);
					}
					align_text("Numpad 2", ImGui::GetContentRegionAvail().x);
																									
					uintptr_t wanted_level_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8, 0x18 });  // Wanted Level Stars
					uintptr_t chaos_meter_ptr = mem::FindAddress(moduleBase + 0x4D9FC88, { 0x7A8, 0x0 });  // Chaos Meter
					if (ImGui::Checkbox("Wanted Level", &wanted_Flag))
					{
						if (wanted_level_ptr && chaos_meter_ptr)
						{
							wantedLevel = *(DWORD*)wanted_level_ptr;
							chaosLevel = *(DWORD*)chaos_meter_ptr;
						}

						PlayToggleSound(wanted_Flag);
					}

					if (wanted_level_ptr != NULL)
					{
						ImGui::SameLine();
						ImGui::SetNextItemWidth(300.0f * scale); // Set the width to 300 pixels
						if (ImGui::SliderInt("##WantedLevel", (int*)(wanted_level_ptr), 0, 6))
						{
							Set_Wanted(*(int*)(wanted_level_ptr));

							PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
						}
						ImGui::SameLine();
						HelpMarker("Check the box to freeze Wanted Level. Note: If cops don't come after you (act aloof) at first, then attack them or do some sort of crime for it to take effect.");
					}
					align_text("Numpad 3", ImGui::GetContentRegionAvail().x);
										
					if (ImGui::Checkbox("Freeze Mission Timer", &timer1_Flag))
					{
						PlayToggleSound(timer1_Flag);
					}
					align_text("Numpad 4", ImGui::GetContentRegionAvail().x);

					if (ImGui::Checkbox("Change Time of Day", &time_Flag))
					{
						PlayToggleSound(time_Flag);
					}
					ImGui::SameLine();
					HelpMarker("F6: Increase Time\nF7: Reverse Time\nDon't recommend going higher than 23 hours or lower than 0 hours.");
					if (time_Flag)
					{
						if (ImGui::Button("+", ImVec2(130.0f * scale, 50.0f * scale)))
						{
							increase_Time_Of_Day();
							
							PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
						}
						ImGui::SameLine();
						if (ImGui::Button("-", ImVec2(130.0f * scale, 50.0f * scale)))
						{
							decrease_Time_Of_Day();

							PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
						}
					}

					int* money_ptr = reinterpret_cast<int*>(moduleBase + 0x516E158);
					if (money_ptr)
					{
						ImGui::Text("0x%llX", (unsigned long long)(money_ptr));
						ImGui::SameLine();
						int step{ 10000 };
						ImGui::SetNextItemWidth(300.0f * scale); // Set the width to 300 pixels
						if (ImGui::InputScalar("Money", ImGuiDataType_S32, money_ptr, &step, nullptr, nullptr, ImGuiInputTextFlags_EnterReturnsTrue))
						{
							PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
						}
					}

					static const char* items3[] = { "Clear", "Rainy", "Foggy" };
					static int selectedItem3 = 0;
					ImGui::Text("Change Weather  ");
					ImGui::SameLine();
					ImGui::SetNextItemWidth(270.0f * scale);
					if (ImGui::Combo("Select an option", &selectedItem3, items3, IM_ARRAYSIZE(items3)))
					{
						Change_Weather(selectedItem3);

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}

					ImGui::EndTabItem();
				}

				if (ImGui::BeginTabItem("Weapon"))
				{
					if (ImGui::Checkbox("Infinite Ammo & No Reload", &ammo_Flag))
					{
						PlayToggleSound(ammo_Flag);
					}
					ImGui::SameLine();
					HelpMarker("Make sure you have at least 1 ammo in your weapon when you use this.");
					align_text("Numpad 5", ImGui::GetContentRegionAvail().x);

					static const char* items2[] = { "Unarmed", "Baseball Bat", "Colt 45", "Uzi", "Shotgun", "AK-47",
					"M16", "Sniper Rifle", "Rocket Launcher", "Flamethrower", "Molotov", "Grenade", "Detonator"};
					static int selectedWeapon = 0;
					ImGui::SetNextItemWidth(450.0f * scale);
					if (ImGui::BeginCombo("Select an option", items2[selectedWeapon]))
					{
						bool is_selected = false;

						for (int i = 0; i < IM_ARRAYSIZE(items2); ++i)
						{
							is_selected = false;

							if (i == (int)selectedWeapon)
								is_selected = true;

							if (_stricmp(items2[i], "N/A"))
							{
								if (ImGui::Selectable(items2[i], is_selected))
								{
									selectedWeapon = i;
								}
							}

							if (is_selected)
								ImGui::SetItemDefaultFocus();
						}

						ImGui::EndCombo();
					}
					
					if (ImGui::Button("Give Individual Weapon"))
					{
						weapontogive = (WEAPONS)selectedWeapon;
						giveweapon_counter++;

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::NewLine();

					if (ImGui::Button("Give All Weapons"))
					{
						giveweapon_counter2++;

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					
					ImGui::EndTabItem();
				}

				if (ImGui::BeginTabItem("Fly/Teleport"))
				{
					if (ImGui::Checkbox("Player Speed", &pSpeed_Flag))
						PlayToggleSound(pSpeed_Flag);
					ImGui::SameLine();
					HelpMarker("Horizontal movement. Enable Player Fly separately to float and move vertically.\n\nKeyboard:\nhold Left Shift and control direction with mouse\nT - Speed up\nG - Slow down\n\nController:\nhold A and control direction with left stick");
					align_text("Numpad 6", ImGui::GetContentRegionAvail().x);
					if (ImGui::Checkbox("Player Fly", &pFly_Flag))
						PlayToggleSound(pFly_Flag);
					ImGui::SameLine();
					HelpMarker("Float and move vertically. Enable Player Speed separately for horizontal movement.\n\nKeyboard:\nSpace - Upwards\nCaps Lock - Downwards\nT - Speed up\nG - Slow down\n\nController:\nRB - Upwards\nD-pad down - Downwards");
					if (pSpeed_Flag || pFly_Flag)
					{
						ImGui::Text("Player Speed Modifier");
						ImGui::SameLine();
						ImGui::SetNextItemWidth(400.0f * scale);
						ImGui::SliderFloat("##PlayerSpeedSlider", &playerSpeed, 0.05f, 3.0f, "%.2f");
					}

					if (ImGui::Checkbox("Vehicle Speed", &vSpeed_Flag))
						PlayToggleSound(vSpeed_Flag);
					ImGui::SameLine();
					HelpMarker("Horizontal movement. Enable Vehicle Fly separately to float and move vertically.\n\nKeyboard:\nhold Left Shift and control direction with mouse\nT - Speed up\nG - Slow down\n\nController:\nhold A and control direction with left stick");
					align_text("Numpad 7", ImGui::GetContentRegionAvail().x);
					if (ImGui::Checkbox("Vehicle Fly", &vFly_Flag))
						PlayToggleSound(vFly_Flag);
					ImGui::SameLine();
					HelpMarker("Float and move vertically. Enable Vehicle Speed separately for horizontal movement.\n\nKeyboard:\nSpace - Upwards\nCaps Lock - Downwards\nT - Speed up\nG - Slow down\n\nController:\nhold A with RB to go upwards\nhold A with D-pad down to go downwards");
					if (vSpeed_Flag || vFly_Flag)
					{
						ImGui::Text("Vehicle Speed Modifier");
						ImGui::SameLine();
						ImGui::SetNextItemWidth(400.0f * scale);
						ImGui::SliderFloat("##VehicleSpeedSlider", &vehicleSpeed, 0.05f, 3.0f, "%.2f");
					}

					if (ImGui::Button("Save Location"))
					{
						SaveLocation();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					HelpMarker("Works for vehicle too");
					align_text("Ctrl+F2", ImGui::GetContentRegionAvail().x);

					if (ImGui::Button("Teleport to Saved Location"))
					{
						LoadLocation();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					HelpMarker("Works for vehicle too.\nNote: If you're going to use this with vehicle, then I suggest lifting your vehicle in air a bit (with Fly/No Clip) before doing so, otherwise your vehicle might flip upon teleport.");
					align_text("Ctrl+F3", ImGui::GetContentRegionAvail().x);

					if (ImGui::Button("Undo Teleport"))
					{
						UndoLocation();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					HelpMarker("Works for vehicle too.\nNote: If you're going to use this with vehicle, then I suggest lifting your vehicle in air a bit (with Fly/No Clip) before doing so, otherwise your vehicle might flip upon teleport.");
					align_text("Ctrl+F4", ImGui::GetContentRegionAvail().x);

					/*ImGui::Checkbox("Get Waypoint Coordinates", &waypoint_Flag);
					ImGui::SameLine();
					HelpMarker("Need to activate this so that it fetches the Waypoint coordinates before using 'Teleport to Waypoint'");*/

					if (ImGui::Button("Teleport to Waypoint"))
					{
						WaypointTeleport();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					HelpMarker("Works for vehicle too.\nNote: If you're going to use this with vehicle, then I suggest lifting your vehicle in air a bit (with Fly/No Clip) before doing so, otherwise your vehicle might flip upon teleport.");
					align_text("Ctrl+F5", ImGui::GetContentRegionAvail().x);

					ImGui::NewLine();
					if (ImGui::TreeNode("Coordinates"))
					{
						uintptr_t playerObj = Get_PlayerVehicle_Object();
						if (playerObj)
						{
							float* playerX_ptr = reinterpret_cast<float*>(playerObj + 0x38);
							float* playerY_ptr = reinterpret_cast<float*>(playerObj + 0x3C);
							float* playerZ_ptr = reinterpret_cast<float*>(playerObj + 0x40);
							
							ImGui::Text("0x%llX", (unsigned long long)(playerX_ptr));
							ImGui::SameLine();
							ImGui::SetNextItemWidth(150.0f * scale);
							ImGui::InputFloat("Player X", playerX_ptr, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ReadOnly);
							
							ImGui::Text("0x%llX", (unsigned long long)(playerY_ptr));
							ImGui::SameLine();
							ImGui::SetNextItemWidth(150.0f * scale);
							ImGui::InputFloat("Player Y", playerY_ptr, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ReadOnly);
							
							ImGui::Text("0x%llX", (unsigned long long)(playerZ_ptr));
							ImGui::SameLine();
							ImGui::SetNextItemWidth(150.0f * scale);
							ImGui::InputFloat("Player Z", playerZ_ptr, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ReadOnly);

							ImGui::Spacing();
							ImGui::Spacing();
							ImGui::Spacing();
							ImGui::Spacing();

							if (waypointBase)
							{
								float* waypointX_ptr = reinterpret_cast<float*>(waypointBase + 0x0);
								float* waypointY_ptr = reinterpret_cast<float*>(waypointBase + 0x4);
								float* waypointZ_ptr = reinterpret_cast<float*>(waypointBase + 0x10);
								
								ImGui::Text("0x%llX", (unsigned long long)(waypointX_ptr));
								ImGui::SameLine();
								ImGui::SetNextItemWidth(150.0f * scale);
								ImGui::InputFloat("Waypoint X", waypointX_ptr, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ReadOnly);
								
								ImGui::Text("0x%llX", (unsigned long long)(waypointY_ptr));
								ImGui::SameLine();
								ImGui::SetNextItemWidth(150.0f * scale);
								ImGui::InputFloat("Waypoint Y", waypointY_ptr, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ReadOnly);
								
								ImGui::Text("0x%llX", (unsigned long long)(waypointZ_ptr));
								ImGui::SameLine();
								ImGui::SetNextItemWidth(150.0f * scale);
								ImGui::InputFloat("Waypoint Z", waypointZ_ptr, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_ReadOnly);
							}
						}

						ImGui::TreePop();
					}

					ImGui::NewLine();

					if (ImGui::Button("Teleport to Hidden Package (proximity)"))
					{
						Pickup_Teleport(HiddenPackage_Coords);

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}

					if (ImGui::Button("Teleport to Rampage (proximity)"))
					{
						Pickup_Teleport(Rampage_Coords);

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					ImGui::Text("  >  ");
					//ImGui::SameLine();
					//ImGui::Dummy(ImVec2(10.0f, 0.0f));
					ImGui::SameLine();
					if (ImGui::Button("Pass Rampage"))
					{
						uintptr_t rampage_ptr = mem::FindAddress(moduleBase + 0x4EFB8F4, {});

						*(BYTE*)rampage_ptr = 0;

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}

					ImGui::SameLine();
					HelpMarker("Based on proximity to pickup. So this will only teleport you to a pickup item if you are near one. You will have to collect the current pickup in order to proceed to the next one. For example: without passing the current Rampage, you will not be able to teleport to the next one.");

					ImGui::EndTabItem();
				}
				
				if (ImGui::BeginTabItem("Vehicle"))
				{
					if (ImGui::Button("Repair Vehicle"))
					{
						Repair_Vehicle();

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					HelpMarker("This will fix any cosmetic and functional damage to your current vehicle. It will not work if you've exited your vehicle.");
					align_text("Numpad 8", ImGui::GetContentRegionAvail().x);
					
					uintptr_t vehicleHP_ptr = mem::FindAddress(moduleBase + 0x516DF08, { 0x330 });
					if (ImGui::Checkbox("Infinite Vehicle Health", &vehicleHP_Flag))
					{
						if (vehicleHP_ptr)
						{
							vehicleHP = *(float*)vehicleHP_ptr;
						}

						PlayToggleSound(vehicleHP_Flag);
					}
					if (vehicleHP_ptr)
					{
						ImGui::SameLine();
						ImGui::Text(" |  0x%llX", (unsigned long long)(vehicleHP_ptr));
					
						ImGui::SameLine();
						ImGui::SetNextItemWidth(90.0f * scale);
						if (ImGui::InputFloat("##VehicleHP", (float*)vehicleHP_ptr, 0.0f, 0.0f, "%.0f", ImGuiInputTextFlags_EnterReturnsTrue))
						{
							vehicleHP = *(float*)vehicleHP_ptr;
						}
					}
					ImGui::SameLine();
					HelpMarker("This works for your current vehicle. It will not work if you've exited your vehicle. Check the box to freeze Vehicle Health.");
					align_text("Numpad 9", ImGui::GetContentRegionAvail().x);

					static const char* items[] = { "Purple", "Green", "Yellow", "Yellow 2", "Orange", "Salmon",
						"Cherry Red", "Red", "Blue", "Bright Blue", "Light Blue", "Navy", "Teal", "Teal 2", "Grey",
						"Black", "White" };
					static int selectedItem = 0;

					ImGui::Text("Vehicle Color Changer  ");
					ImGui::SameLine();
					ImGui::SetNextItemWidth(230.0f * scale);
					if (ImGui::Combo("Select an option", &selectedItem, items, IM_ARRAYSIZE(items)))
					{
						selected_veh_color = selectedItem;
						veh_colorchange_counter++;

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}
					ImGui::SameLine();
					HelpMarker("Enter a vehicle then pick your color");

					if (ImGui::ColorEdit3("Primary Color Picker", (float*)&primary_color))
					{
						primary_material_counter++;
					}
					if (ImGui::ColorEdit3("Secondary Color Picker", (float*)&secondary_color))
					{
						secondary_material_counter++;
					}

					ImGui::NewLine();

					ImGui::PushID("MyCombo");
					static const char* items4[] = { "LANDSTALKER","IDAHO","STINGER","LINERUNNER","PERENNIAL","SENTINEL","PATRIOT",
						"FIRE TRUCK","TRASHMASTER","STRETCH","MANANA","INFERNUS","BLISTA","PONY","MULE","CHEETAH","AMBULANCE",
						"FBI CAR","MOONBEAM","ESPERANTO","TAXI","KURUMA","BOBCAT","MR. WHOOPEE","BF INJECTION","MANANA (CORPSE)","POLICE",
						"ENFORCER","SECURICAR","BANSHEE","PREDATOR","BUS","RHINO","BARRACKS OL","TRAIN","POLICE HELICOPTER","DODO",
						"COACH","CABBIE","STALLION","RUMPO","RC BANDIT","BELLYUP","MR. WONGS","MAFIA SENTINEL","YARDIE LOBO",
						"YAKUZA STINGER","DIABLO STALLION","CARTEL CRUISER","HOODS RUMPO XL","AIR TRAIN","DEAD DODO","SPEEDER",
						"REEFER","PANLANTIC","FLATBED","YANKEE","ESCAPE","BORGNINE TAXI","TOYZ VAN","GHOST"};
					static int selectedItem4 = 0;

					ImGui::Text("Vehicle Spawner  ");

					static ImGuiTextFilter filter;

					ImGui::SetNextItemWidth(350.0f * scale);
					if (ImGui::BeginCombo("Select an option", items4[selectedItem4]))
					{
						//ImGui::SameLine();
						ImGui::SetNextItemWidth(350.0f * scale);
						ImGui::InputText("Search Vehicle", filter.InputBuf, IM_ARRAYSIZE(filter.InputBuf));
						filter.Build();
						for (int n = 0; n < IM_ARRAYSIZE(items4); n++)
						{
							if (filter.PassFilter(items4[n]) || filter.InputBuf[0] == '\0')
							{
								bool is_selected = (selectedItem4 == n);
								if (ImGui::Selectable(items4[n], is_selected))
									selectedItem4 = n;
								if (is_selected)
									ImGui::SetItemDefaultFocus();
							}
						}
						ImGui::EndCombo();
					}

					ImGui::PopID();

					if (ImGui::Button("Spawn Vehicle"))
					{
						vehicletospawn = (VEHICLES)vehicleEnumMap[selectedItem4];
						spawnvehicle_counter++;

						//Create_Vehicle((VEHICLES)vehicleEnumMap[selectedItem4]);  // if don't want to call from mainthread

						PlaySoundA(MAKEINTRESOURCEA(102), dll_handle, SND_RESOURCE | SND_ASYNC);
					}

					ImGui::EndTabItem();
				}

				/*if (ImGui::BeginTabItem("Credits"))
				{
					ImGui::Text("Trainer by Zenbeau.\nSpecial thanks to seifmagdi for his continuous support.");
					ImGui::EndTabItem();
				}*/
				if (ImGui::BeginTabItem("Misc"))
				{
					fontManager.FontCombo(dll_handle);
					fontManager.ColorControls(dll_handle);
					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}
			ImGui::PopStyleColor();
			ImGui::PopStyleColor(appearanceStyleColorCount);
			ImGui::End();
		}
	}
	ImGui::EndFrame();
	ImGui::Render();

	ID3D11RenderTargetView* previousRenderTargets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
	ID3D11DepthStencilView* previousDepthStencil = nullptr;
	p_context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,
		previousRenderTargets, &previousDepthStencil);
	p_context->OMSetRenderTargets(1, &mainRenderTargetView, nullptr);
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	TrainerLog::Submitted(ShowMenu,
		static_cast<int>(ImGui::GetDrawData()->DisplaySize.x), static_cast<int>(ImGui::GetDrawData()->DisplaySize.y),
		ImGui::GetDrawData()->TotalVtxCount, ImGui::GetDrawData()->TotalIdxCount);
	p_context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,
		previousRenderTargets, previousDepthStencil);
	for (ID3D11RenderTargetView* target : previousRenderTargets)
		if (target) target->Release();
	if (previousDepthStencil) previousDepthStencil->Release();
	// Never retain a startup buffer across Present or ResizeBuffers.
	mainRenderTargetView->Release();
	mainRenderTargetView = nullptr;

	const auto result = TRAINER_LOG_STATUS("Original Present", p_present(p_swap_chain, sync_interval, flags));
	if (Detach_ImGui.load() && flightCleanupComplete.load())
		Shutdown();
	return result;
}


HRESULT WINAPI detour_resizebuffers(IDXGISwapChain* swapchain, UINT BufferCount, UINT Width, UINT Height, DXGI_FORMAT NewFormat, UINT SwapChainFlags)
{
	// Render targets are released after each frame; do not cache a resized buffer.
	return TRAINER_LOG_STATUS("p_resizebuffers", p_resizebuffers(swapchain, BufferCount, Width, Height, NewFormat, SwapChainFlags));
}

DWORD __stdcall EjectThread(LPVOID lpParameter)
{
	Sleep(750);
	TrainerLog::Close();
    FreeLibraryAndExitThread(dll_handle, 0);
	return 0;
}

void Shutdown()
{
    TrainerLog::Write("Shutdown requested; restoring trainer hooks and rendering state.");
    TrainerLog::Flush();
	fontManager.SaveConfiguration();
	// Cleanup
	if (TRAINER_LOG_STATUS("MH_DisableHook", MH_DisableHook(MH_ALL_HOOKS)) != MH_OK) {
		return;
	}
	TrainerInputCapture::Shutdown();
	if (TRAINER_LOG_STATUS("MH_Uninitialize", MH_Uninitialize()) != MH_OK)
	{
		return;
	}
			
			// Restore bytes back when uninjecting cheat //

	// Godmode cheat hook
	uintptr_t module_address0 = moduleBase + 0x10F7020;
	setmemory_back((void*)module_address0, (BYTE*)"\x48\x89\x5C\x24\x18\x55\x56\x57\x41\x54\x41\x55\x41\x56", 14);
													   
	// Super Damage / One Hit Kill cheat hook
	uintptr_t module_address1 = moduleBase + 0x10F702E;
	setmemory_back((void*)module_address1, (BYTE*)"\x41\x57\x48\x81\xEC\x80\x00\x00\x00\x0F\xB6\x05\x31\xC0\xEC\x03", 16);

	// Infinite Ammo cheat hook
	uintptr_t module_address2 = moduleBase + 0x117DA72;
	setmemory_back((void*)module_address2, (BYTE*)"\x83\x7F\x08\x00\x0F\x8E\x03\x06\x00\x00\x41\x8D\x46\xFE", 14);

	// Wanted Level (top of function) cheat hook
	uintptr_t module_address3 = moduleBase + 0x10A71F0;
	setmemory_back((void*)module_address3, (BYTE*)"\x8B\x01\x8B\x15\xD0\x07\xCC\x03\x44\x8B\x41\x18\x3B\xC2", 14);
													     
	// get Waypoints cheat hook
	uintptr_t module_address4 = moduleBase + 0x10B91EF;
	setmemory_back((void*)module_address4, (BYTE*)"\xF3\x44\x0F\x10\x4C\xC8\x0C\xF3\x44\x0F\x10\x44\xC8\x10", 14);

	// Freeze Mission Timer cheat hook
	uintptr_t module_address5 = moduleBase + 0x10804F5;
	setmemory_back((void*)module_address5, (BYTE*)"\xF3\x48\x0F\x2C\xC0\x44\x2B\xC0\x47\x89\x84\x21\x70\x04\xFD\x04", 16);

	// Free Mouse Cursor hook
	uintptr_t module_address6 = moduleBase + 0x1B698F0;
	setmemory_back((void*)module_address6, (BYTE*)"\x48\x89\x5C\x24\x10\x48\x89\x74\x24\x18\x57\x48\x83\xEC\x20", 15);

	// Freeze Rotation (top of function) hook
	uintptr_t module_address7 = moduleBase + 0x1090DA0;
	setmemory_back((void*)module_address7, (BYTE*)"\x48\x83\xEC\x28\xF3\x0F\x10\x59\x08\xF3\x0F\x10\x2D\x0B\x98\xFA\x03", 17);

	// for calling functions from the Main Thread (this is the function accessing health every frame)
	/*uintptr_t module_address8 = moduleBase + 0x31D98F0;
	setmemory_back((void*)module_address8, (BYTE*)"\x48\x8B\xC4\x55\x57\x48\x8D\xA8\xF8\xFE\xFF\xFF\x48\x81\xEC\xF8\x01\x00\x00", 19);*/

	// Main Thread call (health access function)
	uintptr_t module_address8 = moduleBase + 0x10CCCB0;
	setmemory_back((void*)module_address8, (BYTE*)"\x48\x8B\xC4\x55\x57\x41\x55\x48\x8D\xA8\xB8\xFE\xFF\xFF", 14);

	// Pickup Coords (Hidden packages, rampage, bribes etc.)
	uintptr_t module_address9 = moduleBase + 0x10A3A12;
	setmemory_back((void*)module_address9, (BYTE*)"\xF3\x0F\x10\x53\x3C\xF3\x0F\x5C\x15\x55\xA4\x0C\x04\xF3\x0F\x5C\x0D\x49\xA4\x0C\x04", 21);

	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	if (mainRenderTargetView) { 
	mainRenderTargetView->Release(); 
	mainRenderTargetView = nullptr; }

	if (p_context) { 
	p_context->Release(); 
	p_context = nullptr; }

	if (p_device) {
	p_device->Release();
	p_device = nullptr; }

	TRAINER_LOG_WIN32("SetWindowLongPtr", SetWindowLongPtr(window, GWLP_WNDPROC, (LONG_PTR)(oWndProc)));
	CreateThread(0, 0, EjectThread, 0, 0, 0);
}

//"main" loop
int WINAPI mainthread()
{
    TrainerLog::WorkerSession logSession(dll_handle, "DX11");
	/*while (*(HANDLE*)(moduleBase + 0x548AA50) == NULL)
	{
		Sleep(1250);
	}*/

	Sleep(3000);
		
	bool presentReady = false;
	for (int attempt = 0; attempt < 5 && !presentReady; ++attempt)
	{
		presentReady = TRAINER_LOG_BOOL("get_present_pointer", get_present_pointer());
		if (!presentReady) Sleep(1000);
	}
	if (!presentReady)
		return 1;

	MH_STATUS status = TRAINER_LOG_STATUS("MH_Initialize", MH_Initialize());
	if (status != MH_OK)
	{
		return 1;
	}

	if (TRAINER_LOG_STATUS("MH_CreateHook detour_present", MH_CreateHook(reinterpret_cast<void**>(p_present_target), &detour_present, reinterpret_cast<void**>(&p_present))) != MH_OK) {
		return 1;
	}

	if (TRAINER_LOG_STATUS("MH_CreateHook detour_resizebuffers", MH_CreateHook(reinterpret_cast<void**>(p_resizebuffers_target), &detour_resizebuffers, reinterpret_cast<void**>(&p_resizebuffers))) != MH_OK) {  // new
		return 1;
	}

	if (TRAINER_LOG_STATUS("MH_CreateHook FlightPlayerProcessControl",
		MH_CreateHook((void*)(moduleBase + 0x1107000), &FlightPlayerProcessControl,
			reinterpret_cast<void**>(&originalPlayerProcessControl))) != MH_OK)
		return 1;

	SetupGameHooks();
    TrainerLog::Write("Existing game hook setup completed.");
    TrainerLog::Flush();

	if (TRAINER_LOG_STATUS("MH_EnableHook", MH_EnableHook(MH_ALL_HOOKS)) != MH_OK) {
		return 1;
	}

	TrainerLog::Ready();

    while (!Detach_ImGui.load())
	{
        TrainerLog::Heartbeat();
		if (GetAsyncKeyState(VK_MENU) & 0x8000 && GetAsyncKeyState(VK_END) & 0x8000)
		{
			Detach_ImGui = true;
			break;
		}
		Sleep(10);
	}
	return 0;
}


BOOL __stdcall DllMain(HINSTANCE hModule, DWORD dwReason, LPVOID lpReserved)
{
	if (dwReason == DLL_PROCESS_ATTACH)
	{
		dll_handle = hModule;
		CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)mainthread, NULL, 0, NULL);
	}
	else if (dwReason == DLL_PROCESS_DETACH)
	{

	}
	return TRUE;
}
