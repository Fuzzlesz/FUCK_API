#pragma once
#include "FUCK_API.h"

// ==================================================
// [ OPTIONAL ] CAMERA (API v7+)
// ==================================================
//
// Moves the game's camera with FUCK's shared controls. These always need Ctrl or RB held:
//   Ctrl + WASD/QE/RF          pan, orbit, pitch
//   Ctrl + Shift + WASD/QE/RF  zoom, FOV, roll, pitch
//   Middle-drag                pan (Ctrl: pitch, Ctrl+Shift: roll, +Right: orbit)
//   Ctrl (+Shift) + Scroll     zoom (FOV)
//   RB + sticks / triggers     pan, orbit, zoom, FOV (RB+LB: roll, pitch)
//   Right-drag, RB + X/Y       turn the subject
//
// While the controls are in use, FUCK blocks their input from the game:
//   - the middle or right mouse button, or RB, while held. A quick tap of RB still reaches the game, for menus' bumpers
//   - Ctrl, but only together with the camera's keys or the wheel
// Ctrl and Shift on their own still reach the game, so other mods' shortcuts keep working.
//
// One plugin owns the camera at a time, through a session on one of three bases:
//   kOffset       A camera the game holds still, e.g. RaceMenu's. FUCK's moves are offsets on it.
//   kThirdPerson  The player's third-person camera, e.g. in the inventory. Held where it was when the session began, even
//                 while time runs (Skyrim Souls). SmoothCam is paused for the session.
//   kFree         The game's free camera, entered for the session and left after.
//
// kOffset and kThirdPerson (the offset bases) are driven by the client each frame: RevertCamera() before the game moves its
// camera, and UpdateCamera() after. kFree drives itself.
//
// A new session ends the current one, unless that's kResumable. Then it's paused, and resumes once the new one ends.
//
// Get the camera ready before beginning (e.g. switching to third person), and undo your own changes after ending. FUCK only
// restores what it changed: its offsets, the FOV, and the base.
//
// @code
//   class MyCamera : public FUCK::ICameraClient
//   {
//       void OnCameraUpdate(FUCK::CameraControlState& state, float) override
//       {
//           state.inputAllowed = !IsTypingName();
//       }
//   };
//
//   // Menu opens
//   FUCK::CameraSessionOptions opts;
//   opts.client = &myCamera;
//   opts.base   = FUCK::CameraBase::kThirdPerson;
//   FUCK::BeginCameraSession(opts);
//
//   // Each frame, around the game's camera update
//   FUCK::RevertCamera(&myCamera);
//   ...the game moves its camera...
//   FUCK::UpdateCamera(&myCamera, interval);
//
//   // Menu closes
//   FUCK::EndCameraSession(&myCamera);
// @endcode
//
// ==================================================

namespace FUCK
{
	/// @brief A camera event, see CameraEventListener.
	enum class CameraEvent : int
	{
		kBegan,          // a session took the camera
		kEnded,          // a session gave it up. A client starting over ends and begins in one go, so react to what begins instead
		kSubjectChanged  // the session changed who it shows, see SetCameraSubject()
	};

	enum class CameraBase
	{
		// clang-format off
		kOffset,      // A camera the game holds still, e.g. a menu's. FUCK's moves are offsets on it
		kFree,        // The game's free camera, entered when the session begins and left when it ends
		kThirdPerson  // The player's third-person camera, held where it was when the session began, even while time runs.
		              // SmoothCam is paused, and turning the subject changes their heading, so restore it after ending
		// clang-format on
	};

	enum class CameraSessionFlags : int
	{
		// clang-format off
		// Next bit: 25
		kNone             = 0,

		// The session and the game
		kBlockControls    = 1 << 0,  // The game gets no input. FUCK's controls and hotkeys still work
		kDisableSaving    = 1 << 1,  // Saving is off for the session, so a save can't catch the camera mid-move. Same as Photo Mode
		kFreezeTime       = 1 << 2,  // Soft pause, so the world holds still for the session
		kResumable        = 1 << 8,  // A newer session pauses this one instead of ending it, and it resumes when that one ends
		kRunEffects       = 1 << 23, // Play the subject's visual effects while a menu pauses or freezes the world
		kRunAnimation     = 1 << 24, // Offset bases: animate the subject, their horse, and anyone framed with them while a menu pauses or freezes the world. Does nothing if you already animate the subject yourself, and frozen actors stay still (SetActorFrozen)
		kRunPhysics       = 1 << 10, // Keep FSMP and CBPC physics moving while the game is paused, e.g. by a menu
		kHideObstructions = 1 << 17, // Hide anything between the camera and the subject, and bring it back after. Never hides the subject, their horse, anyone framed with them, or anyone they're holding
		kHoldHeadStill    = 1 << 19, // Stop the subject's head from tracking anything, e.g. the camera. Restored when the session pauses or ends, and follows SetCameraSubject()

		// Controls
		kPivotAtCamera    = 1 << 3,  // Orbit turns the camera in place instead of circling the subject
		kZoomAcceleration = 1 << 4,  // Zooming speeds up while held, for crossing long distances
		kPresetHotkeys    = 1 << 5,  // Ctrl+1-9 loads the preset with that number, set in the presets list
		kNoKeyboard       = 1 << 9,  // No Ctrl+WASD/QE/RF, for menus that use those keys. Mouse and gamepad controls still work
		kNoTurning        = 1 << 12, // Right-drag and RB+X/Y don't turn the subject, e.g. if they're sitting
		kNoModifier       = 1 << 20, // The camera's keys and wheel work without Ctrl (Shift still gives the second set), and are blocked from the game. Ctrl+1-9 presets and middle-drag moves still use Ctrl
		kInstantMoves     = 1 << 18, // SetCameraOffsets(), LoadCameraPreset(), SetCameraBodyFraming(), and SetCameraSubject() are instant, for clients that ease or cut the camera themselves. The shared controls and kFollowPose still ease

		// Where the camera starts
		kFaceCamera       = 1 << 6,  // Turn the subject to face the camera when the session begins
		kCameraToFront    = 1 << 13, // Third-person base: start in front of the subject, or looking down from their feet if they're lying down (IsLyingDown). The opposite of kFaceCamera
		kFreshBase        = 1 << 15, // Third-person base: start from a set view behind the subject, or in front with kCameraToFront, instead of wherever the game's camera was. Body framing sets the distance
		kRememberCamera   = 1 << 7,  // Offset bases: save the camera for the context when the session ends, and open there next time. Doesn't save the subject's facing without kRememberFacing
		kRememberFacing   = 1 << 14, // With kRememberCamera: saves the subject's facing too, relative to the camera. Wins over kFaceCamera
		kStartFromView    = 1 << 21, // Start from the view last on screen, e.g. another session's or a conversation camera, then ease to the starting FOV and framing. Wins over kRememberCamera. A client starting over from its own view cuts instead
		kContinueView     = 1 << 22, // Offset bases, over a kResumable session with the same subject and base: take over its camera seamlessly, with its framing, part, FOV, kFrameUpperBody, kFollowPose, kNoTurning, kHoldHeadStill, kHideObstructions, and kRunAnimation, and the subject's facing. When this ends, that session eases back to its own starting view and facing. Wins over kStartFromView, kRememberCamera, startFramed, and kFaceCamera. Does nothing if there's no such session

		// Body framing
		kFollowPose       = 1 << 11, // Offset bases: reframe the body when its height changes, e.g. sitting or standing up from a kneel
		kFrameUpperBody   = 1 << 16  // Offset bases: body framing only fits the upper body, from the waist up
		// clang-format on
	};

	inline CameraSessionFlags  operator|(CameraSessionFlags a, CameraSessionFlags b) { return static_cast<CameraSessionFlags>(static_cast<int>(a) | static_cast<int>(b)); }
	inline bool                operator&(CameraSessionFlags a, CameraSessionFlags b) { return (static_cast<int>(a) & static_cast<int>(b)) != 0; }
	inline CameraSessionFlags& operator|=(CameraSessionFlags& a, CameraSessionFlags b) { return a = a | b; }

	/// @brief Where the camera is and where it's looking. Angles in radians, FOV in degrees.
	/// @note Pitch and yaw match the free camera's. Roll turns the view around where it's looking.
	struct CameraPose
	{
		RE::NiPoint3 position{ 0.0f, 0.0f, 0.0f };
		float        pitch = 0.0f;
		float        yaw   = 0.0f;
		float        roll  = 0.0f;
		float        fov   = 0.0f;
	};

	/// @brief A screen area, from -1 to 1 on each axis. X is right and Y is up.
	struct CameraScreenRect
	{
		float centreX    = 0.0f;
		float centreY    = 0.0f;
		float halfHeight = 1.0f;
	};

	/// @brief Filled by the client each frame, in OnCameraUpdate().
	struct CameraControlState
	{
		bool inputAllowed   = true;   // false drops queued input, and waits for buttons to be released
		bool mouseLocked    = false;  // true while the mouse is over your own UI, including through a press that began there, so the camera ignores it. Set it on hover, as a press is handled before your next update
		bool gamepadBlocked = false;  // true while you're using the gamepad for your own controls, so the camera ignores it
		bool uiShown        = true;   // false while your UI is hidden, so FUCK ignores ImGui hovering and the camera keeps the mouse
		bool cameraMoves    = true;   // false turns off moving the camera, e.g. if you have sliders instead. Turning the subject still works
	};

	/// @brief Axes from -1 to 1, for clients with their own camera controls.
	struct CameraMove
	{
		float panX  = 0.0f;
		float panZ  = 0.0f;
		float zoom  = 0.0f;
		float orbit = 0.0f;
	};

	/// @brief CameraMove with every control, for MoveCamera(). Axes from -1 to 1. Positive fov widens.
	struct CameraMoveEx
	{
		std::uint32_t size = sizeof(CameraMoveEx);  // Lets later versions add controls, leave as is

		float panX  = 0.0f;
		float panZ  = 0.0f;
		float zoom  = 0.0f;
		float orbit = 0.0f;
		float pitch = 0.0f;
		float roll  = 0.0f;
		float fov   = 0.0f;
	};

	/// @brief Offset bases: the camera's moves from its base (and body framing), in the base camera's own axes.
	/// X is right, Y is forward, and Z is up, in game units. Angles in radians, FOV in degrees (0 for unchanged).
	struct CameraOffsets
	{
		RE::NiPoint3 translate{ 0.0f, 0.0f, 0.0f };
		float        orbit = 0.0f;
		float        pitch = 0.0f;
		float        roll  = 0.0f;
		float        fov   = 0.0f;
	};

	/// @brief Implement this to own a camera session.
	/// @note These methods can never change, as FUCK can't call ones an older client was built without.
	class ICameraClient
	{
	public:
		virtual ~ICameraClient() = default;

		/// @brief Called each frame before the camera moves, by UpdateCamera() for the offset bases, or by the free camera for kFree.
		/// Fill in the state, and call MoveCamera() for your own controls.
		virtual void OnCameraUpdate(CameraControlState&, float) {}

		/// @brief Only asked when a scroll is about to zoom, so costly checks are fine here.
		virtual bool IsCameraScrollBlocked() { return false; }

		/// @brief Another plugin began a session, so this one's ended and the camera's been reset.
		virtual void OnCameraTakenOver() {}

		/// @brief The final position, after FUCK's own moves. Change it to move the camera somewhere else.
		/// @note Called whenever the game asks for the camera's position, which can be more than once a frame.
		virtual void OnCameraFinalPosition(RE::NiPoint3&) {}

		/// @brief kResumable: another plugin began a session, so this one's paused and the camera's back where the game had it.
		/// It can still be ended, but other calls do nothing until it resumes.
		virtual void OnCameraPaused() {}

		/// @brief The session that paused this one has ended, so this one carries on where it left off.
		virtual void OnCameraResumed() {}
	};

	struct CameraSessionOptions
	{
		std::uint32_t  size    = sizeof(CameraSessionOptions);  // Lets later versions add options, leave as is
		ICameraClient* client  = nullptr;
		const char*    context = nullptr;  // Names the presets and remembered camera for this session. nullptr for this plugin's name. Copied
		CameraBase     base    = CameraBase::kOffset;
		RE::Actor*     subject = nullptr;  // Who's orbited, framed, and turned. nullptr for the player

		CameraSessionFlags flags = CameraSessionFlags::kNone;

		// clang-format off
		// Offset bases: begin with the subject's whole body framed in this area, without the swoop.
		// A camera remembered while framed uses this area too, and keeps its moves
		bool             startFramed   = false;
		CameraScreenRect framingRect;
		float            framingMargin = 0.0f;  // 0 for FUCK's default room around the body. See SetCameraBodyFraming()
		// clang-format on

		// Framed side by side with the subject, but never orbited or turned. nullptr for none
		RE::Actor* alsoFramed = nullptr;

		// Offset bases: the starting FOV in degrees, which ResetCamera() goes back to. 0 for the game's. A remembered camera keeps its FOV
		// changes on top of it. With startFramed, it's applied along with the framing, once the body can be measured
		float startFov = 0.0f;

		// Offset bases: how far the base camera looks down on the subject, in radians. Negative looks up. The framing still fits them.
		// Kept by ResetCamera(), as it's part of the base
		float startTilt = 0.0f;
	};

	/// @brief What SetCameraStartView() changes. Same as in CameraSessionOptions.
	struct CameraStartView
	{
		std::uint32_t size = sizeof(CameraStartView);  // Lets later versions add options, leave as is
		float         fov  = 0.0f;                     // degrees, 0 for the game's
		float         tilt = 0.0f;                     // radians, down
	};

	/// @brief A bone for CameraSubjectPose: the node's name, and its rotation relative to its parent, like the skeleton's animations use.
	/// Bones the subject doesn't have are skipped.
	struct CameraBonePose
	{
		const char*   node = nullptr;  // e.g. "NPC R Hand [RHnd]"
		RE::NiMatrix3 rotate;
	};

	/// @brief Holds some of the subject's bones over their animation, e.g. a raised hand. Only sets rotations, so the skeleton's
	/// proportions don't change. Bones left out keep animating.
	struct CameraSubjectPose
	{
		std::uint32_t         size      = sizeof(CameraSubjectPose);  // Lets later versions add options, leave as is
		std::uint32_t         boneSize  = sizeof(CameraBonePose);     // Lets later versions add to each bone, leave as is
		const CameraBonePose* bones     = nullptr;                    // Copied
		std::uint32_t         count     = 0;
		float                 weight    = 1.0f;   // How much it overrides the animation, 0 to 1
		float                 blendTime = 0.25f;  // Seconds to ease in, and back out when cleared
	};

	/// @brief A session's view from GetCameraView(), for SetCameraView() to go back to.
	struct CameraView
	{
		std::uint32_t    size = sizeof(CameraView);  // Lets later versions add to it, leave as is
		CameraOffsets    offsets;                    // fov unused, see fovChange
		float            fovChange = 0.0f;           // degrees from the session's starting FOV
		bool             framed    = false;          // whether the subject's body is framed, in framingRect
		CameraScreenRect framingRect;
		float            framingMargin = 0.0f;
		bool             hasFacing     = false;  // whether to restore the subject's facing, in radians from facing the base camera
		float            facing        = 0.0f;
	};

	enum class CameraSettingsFlags : int
	{
		kNone            = 0,
		kSpeeds          = 1 << 0,  // Per-device speed tabs, under a Camera Feel node
		kSelectDeviceTab = 1 << 1,  // Open on the tab for the device in use. Only pass it on the frame your panel opens
		kNoToggles       = 1 << 2   // Leaves out the toggles, e.g. to put your own settings between them and the speeds
	};

	inline CameraSettingsFlags  operator|(CameraSettingsFlags a, CameraSettingsFlags b) { return static_cast<CameraSettingsFlags>(static_cast<int>(a) | static_cast<int>(b)); }
	inline bool                 operator&(CameraSettingsFlags a, CameraSettingsFlags b) { return (static_cast<int>(a) & static_cast<int>(b)) != 0; }
	inline CameraSettingsFlags& operator|=(CameraSettingsFlags& a, CameraSettingsFlags b) { return a = a | b; }

	// --------------------------------------------------
	// Sessions
	// --------------------------------------------------

	/// @brief Takes the camera. Ends any other plugin's session, or pauses it if it's kResumable, and tells its client.
	/// Calling it again with the same client starts its session over.
	/// @return false if the options are invalid.
	inline bool BeginCameraSession(const CameraSessionOptions& options)
	{
		auto i = GetInterface();
		if (!i)
			return false;

		if (options.context)
			return i->BeginCameraSession(&options);

		auto named    = options;
		named.context = g_pluginName;
		return i->BeginCameraSession(&named);
	}

	/// @brief Ends the client's session, resetting the camera and restoring the FOV.
	inline void EndCameraSession(ICameraClient* client)
	{
		if (auto i = GetInterface())
			i->EndCameraSession(client);
	}

	/// @brief Whether the client has the camera. false while paused.
	inline bool IsCameraSessionActive(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraSessionActive(client) : false;
	}

	/// @brief Whether the client's session is paused by a newer one, see kResumable.
	inline bool IsCameraSessionPaused(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraSessionPaused(client) : false;
	}

	/// @brief Whether the running session is showing this actor, as its subject or framed beside them.
	inline bool IsCameraSubject(RE::Actor* actor)
	{
		auto i = GetInterface();
		return i ? i->IsCameraSubject(actor) : false;
	}

	/// @brief Puts the camera back where the game had it. Call before the game moves its camera.
	/// @note Offset bases only, as kFree sessions drive themselves.
	/// Needed if the game moves its camera from last frame's position, e.g. while easing. UpdateCamera() also does this if you didn't.
	inline void RevertCamera(ICameraClient* client)
	{
		if (auto i = GetInterface())
			i->RevertCamera(client);
	}

	/// @brief Runs the controls and applies the camera. Call once a frame, after the game moves its camera.
	/// @note Offset bases only, as kFree sessions drive themselves.
	/// For kThirdPerson, call it from your menu's update, as the game's own camera update doesn't run while paused.
	inline void UpdateCamera(ICameraClient* client, float interval)
	{
		if (auto i = GetInterface())
			i->UpdateCamera(client, interval);
	}

	/// @brief Moves the camera at the device's speed settings, scaled like the shared controls.
	/// @note Only works inside OnCameraUpdate().
	inline void MoveCamera(const CameraMove& move, InputDevice device, float speedMult = 1.0f)
	{
		if (auto i = GetInterface())
			i->MoveCamera(&move, device, speedMult);
	}

	/// @brief The same, with pitch, roll, and FOV.
	inline void MoveCamera(const CameraMoveEx& move, InputDevice device, float speedMult = 1.0f)
	{
		if (auto i = GetInterface())
			i->MoveCameraEx(&move, device, speedMult);
	}

	/// @brief Resets the offsets, body framing, FOV (see startFov), and the subject's facing, but keeps the session.
	inline void ResetCamera(ICameraClient* client)
	{
		if (auto i = GetInterface())
			i->ResetCamera(client);
	}

	/// @brief Whether the camera's been moved, or the subject turned, since the session began.
	inline bool IsCameraModified(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraModified(client) : false;
	}

	/// @brief Changes the subject and who's framed beside them, e.g. to cut between two speakers. The last subject is turned back to how they
	/// faced, and the camera reframes, instantly with kInstantMoves.
	/// @param subject nullptr for the player.
	/// @param alsoFramed nullptr for none.
	/// @return false if the client's session isn't active.
	inline bool SetCameraSubject(ICameraClient* client, RE::Actor* subject, RE::Actor* alsoFramed = nullptr)
	{
		auto i = GetInterface();
		return i ? i->SetCameraSubject(client, subject, alsoFramed) : false;
	}

	/// @brief Turns the subject to face the camera, same as kFaceCamera, e.g. once they've stopped moving.
	/// @param afresh Third-person base: also moves the camera in front of them, level like kFreshBase, and reframes.
	/// @return false if the client's session isn't active.
	inline bool FaceCameraSubject(ICameraClient* client, bool afresh = false)
	{
		auto i = GetInterface();
		return i ? i->FaceCameraSubject(client, afresh) : false;
	}

	/// @brief Swoops the camera to frame the subject's whole body in a screen area, or back again.
	/// If it's already framed, a new area or margin reframes without the swoop, and keeps the camera's offsets.
	/// @param rect The part of the screen to frame the body in, e.g. above a menu's bottom bar.
	/// @param margin Optional. The room around the body, as a scale on its height. 1 is an exact fit. 0 uses FUCK's default, which suits most
	/// screens, so only change it for something like a tight portrait.
	inline void SetCameraBodyFraming(ICameraClient* client, bool framed, const CameraScreenRect& rect, float margin = 0.0f)
	{
		if (auto i = GetInterface())
			i->SetCameraBodyFraming(client, framed, &rect, margin);
	}

	inline bool IsCameraBodyFramed(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraBodyFramed(client) : false;
	}

	/// @brief Frames and orbits a part of the subject, e.g. the head or a held item. Only applies while the body's framed.
	/// @param node A node on the subject, e.g. "NPC Head [Head]". nullptr or empty frames the whole body again.
	/// @param size The part's height to frame, in game units. 0 measures what's attached to the node, so daggers are framed closer than
	/// greatswords. If there's no node, or nothing to measure, it frames the whole body.
	/// @param sideView Orbit to the side of an off-axis part when changing the framing.
	inline void SetCameraPartFraming(ICameraClient* client, const char* node, float size = 0.0f, bool sideView = false)
	{
		if (auto i = GetInterface())
			i->SetCameraPartFraming(client, node, size, sideView);
	}

	/// @brief Turns kFrameUpperBody on or off while the session's running, and reframes.
	inline void SetCameraUpperBody(ICameraClient* client, bool upperBody)
	{
		if (auto i = GetInterface())
			i->SetCameraUpperBody(client, upperBody);
	}

	/// @brief Holds the framing and the base camera's turn, e.g. while the subject's model is rebuilt or a pose eases in. Any framing changes made
	/// in the meantime (area, upper body, part) are applied in one move when you let go.
	inline void SetCameraFramingHeld(ICameraClient* client, bool held)
	{
		if (auto i = GetInterface())
			i->SetCameraFramingHeld(client, held);
	}

	/// @brief Framing starts from the current view if it's close enough, so the camera doesn't jump, e.g. to hold a face steady through a menu's own
	/// camera moves. It then only follows the framed part when SetCameraFramingHeld() lets go, not when the subject turns or idles.
	inline void SetCameraFramingKeepsView(ICameraClient* client, bool keep)
	{
		if (auto i = GetInterface())
			i->SetCameraFramingKeepsView(client, keep);
	}

	/// @brief Offset bases: where the camera is heading, once any easing ends.
	inline bool GetCameraOffsets(ICameraClient* client, CameraOffsets& offsets)
	{
		auto i = GetInterface();
		return i ? i->GetCameraOffsets(client, &offsets) : false;
	}

	/// @brief Offset bases: moves the camera, easing if cinematic like the controls do.
	/// For your own sliders, get the offsets, change a value, then set them.
	inline bool SetCameraOffsets(ICameraClient* client, const CameraOffsets& offsets)
	{
		auto i = GetInterface();
		return i ? i->SetCameraOffsets(client, &offsets) : false;
	}

	/// @brief Offset bases: changes startFov and startTilt while the session's running, e.g. for your own settings. A framed camera updates
	/// instantly, so you can see the result while dragging a slider. ResetCamera() and new framed parts then use these.
	inline bool SetCameraStartView(ICameraClient* client, const CameraStartView& view)
	{
		auto i = GetInterface();
		return i ? i->SetCameraStartView(client, &view) : false;
	}

	/// @brief Offset bases: holds the subject's bones in a pose over their animation, easing in over blendTime. A new pose replaces the last,
	/// and nullptr eases it out. Dropped when the session pauses or ends, or the subject changes.
	/// @return false until the session is running, so try again next frame.
	inline bool SetCameraSubjectPose(ICameraClient* client, const CameraSubjectPose* pose)
	{
		auto i = GetInterface();
		return i ? i->SetCameraSubjectPose(client, pose) : false;
	}

	/// @brief Offset bases: where the view is heading, and how the subject faces, for going back to with SetCameraView().
	/// @return false until the session is running, or if it isn't an offset base.
	inline bool GetCameraView(ICameraClient* client, CameraView& view)
	{
		auto i = GetInterface();
		return i ? i->GetCameraView(client, &view) : false;
	}

	/// @brief Offset bases: goes back to a view from GetCameraView(), along with the subject's facing if it has one.
	/// @param eased Eases there, or lands instantly, e.g. right before EndCameraSession(), so a kRememberCamera session saves this view.
	/// @return false until the session is running, or if it isn't an offset base.
	inline bool SetCameraView(ICameraClient* client, const CameraView& view, bool eased = true)
	{
		auto i = GetInterface();
		return i ? i->SetCameraView(client, &view, eased) : false;
	}

	/// @brief Offset bases: turns the subject, in radians from facing the base camera. 0 is the same as kFaceCamera.
	/// @param eased Turns them over a moment, or instantly with kInstantMoves. Stops if anything else turns them meanwhile.
	/// @return false until the session is running, or if it isn't an offset base.
	inline bool SetCameraSubjectYaw(ICameraClient* client, float yaw, bool eased = true)
	{
		auto i = GetInterface();
		return i ? i->SetCameraSubjectYaw(client, yaw, eased) : false;
	}

	/// @brief Offset bases: eases from the view last on screen to wherever this session has the camera, including FOV. Call it as the camera
	/// underneath jumps, e.g. when a menu re-aims its own, or this session resumes after another.
	/// With no session, it eases to the game's camera instead, e.g. after EndCameraSession(). Not in VR.
	/// @param seconds How long it takes. The session's own moves and framing carry on meanwhile.
	/// @return false if another plugin's session is running, with kInstantMoves, or if nothing's been on screen in the last half a second.
	inline bool EaseCamera(ICameraClient* client, float seconds = 0.4f)
	{
		auto i = GetInterface();
		return i ? i->EaseCamera(client, seconds) : false;
	}

	/// @brief Forgets the camera saved by kRememberCamera, so the next session opens on its starting framing, e.g. for a reset button. A
	/// session that's open now still saves its own when it ends.
	/// @param context The sessions' context, nullptr for this plugin's name.
	inline void ForgetRememberedCamera(const char* context = nullptr)
	{
		if (auto i = GetInterface())
			i->ForgetRememberedCamera(context ? context : g_pluginName);
	}

	/// @brief Where the camera is now, including any moves still easing in, or a pose that hasn't landed yet.
	/// @note Offset bases give it in the base camera's space.
	inline bool GetCameraPose(ICameraClient* client, CameraPose& pose)
	{
		auto i = GetInterface();
		return i ? i->GetCameraPose(client, &pose) : false;
	}

	/// @brief Moves the camera to a pose instantly, clearing offsets and body framing.
	/// @note A pose with fov 0 keeps the current FOV. Offset bases land on it on the next update, then follow the base camera.
	inline bool SetCameraPose(ICameraClient* client, const CameraPose& pose)
	{
		auto i = GetInterface();
		return i ? i->SetCameraPose(client, &pose) : false;
	}

	/// @brief The world camera's current field of view, in degrees.
	inline bool GetCameraFov(float& horizontal, float& vertical)
	{
		auto i = GetInterface();
		return i ? i->GetCameraFov(&horizontal, &vertical) : false;
	}

	// --------------------------------------------------
	// Presets
	// --------------------------------------------------
	//
	// Kept in FUCK's camera folder.
	// Offset-base presets are relative to the session's camera, so each context has its own file (camera\still\<context>.json). They hold
	// the offsets and the subject's facing.
	// kFree presets are world poses shared by every free-camera session, with a file each (camera\free\). They hold the pose, and
	// optionally the subject's position and facing, which are only restored while that cell is loaded.

	/// @brief Saves the current camera, replacing any preset with the same name.
	/// @param name nullptr or empty for the next free "Preset N".
	/// @param withSubject kFree only: also save where the subject stands.
	inline bool SaveCameraPreset(ICameraClient* client, const char* name, bool withSubject = false)
	{
		auto i = GetInterface();
		return i ? i->SaveCameraPreset(client, name, withSubject) : false;
	}

	/// @brief Eases to an offset-base preset if cinematic, or jumps to a kFree one.
	/// @return false if there's no preset of that name, or name is nullptr.
	inline bool LoadCameraPreset(ICameraClient* client, const char* name)
	{
		auto i = GetInterface();
		return i ? i->LoadCameraPreset(client, name) : false;
	}

	/// @return false if there's no preset of that name, or name is nullptr.
	inline bool DeleteCameraPreset(ICameraClient* client, const char* name)
	{
		auto i = GetInterface();
		return i ? i->DeleteCameraPreset(client, name) : false;
	}

	inline int GetCameraPresetCount(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->GetCameraPresetCount(client) : 0;
	}

	/// @return nullptr past the end. Valid until the presets next change.
	inline const char* GetCameraPresetName(ICameraClient* client, int index)
	{
		auto i = GetInterface();
		return i ? i->GetCameraPresetName(client, index) : nullptr;
	}

	// --------------------------------------------------
	// Applets
	// --------------------------------------------------

	/// @brief The presets list with Delete, a name field with Save, and for kFree a checkbox to keep the subject's position.
	/// Picking a preset loads it. With kPresetHotkeys, Ctrl+1-9 over an entry in the open list assigns that hotkey, and Ctrl+0 clears it.
	/// @param width The rows' width, or 0 for the space available.
	/// @return true if a preset was loaded.
	inline bool DrawCameraPresets(ICameraClient* client, float width = 0.0f)
	{
		auto i = GetInterface();
		return i ? i->DrawCameraPresets(client, width) : false;
	}

	/// @brief The camera's settings, saved by FUCK as they change: cinematic movement, inverted tilt and turning, and the speeds with
	/// kSpeeds. To put your own settings in between, call it without kSpeeds, draw yours, then call it again with kSpeeds and kNoToggles.
	/// @return true if anything changed.
	inline bool DrawCameraSettings(CameraSettingsFlags flags = CameraSettingsFlags::kNone)
	{
		auto i = GetInterface();
		return i ? i->DrawCameraSettings(static_cast<int>(flags)) : false;
	}

	/// @brief A help marker listing the controls for the device in use.
	/// @param flags The flags your session uses, so the help matches it even when it isn't running.
	/// @param extraKBM, extraGP Extra text after the camera controls, for your own shortcuts.
	inline void DrawCameraHelpMarker(CameraSessionFlags flags = CameraSessionFlags::kNone, const char* extraKBM = nullptr, const char* extraGP = nullptr)
	{
		if (auto i = GetInterface())
			i->DrawCameraHelpMarker(static_cast<int>(flags), extraKBM, extraGP);
	}

	// --------------------------------------------------
	// Obstructions and sight
	// --------------------------------------------------

	/// @brief Hides anything between the game's camera and an actor, for plugins that place the camera without a session (sessions use
	/// kHideObstructions). Call each frame once the camera's placed, then ClearObstructions() when done.
	/// @note Only one plugin or session can hide things at a time. A new one brings the last one's back.
	inline void UpdateObstructions(RE::Actor* subject, float interval, RE::Actor* alsoFramed = nullptr, bool upperBody = false)
	{
		if (auto i = GetInterface())
			i->UpdateObstructions(g_pluginName, subject, alsoFramed, interval, upperBody);
	}

	/// @brief Brings back everything hidden by this plugin's UpdateObstructions().
	inline void ClearObstructions()
	{
		if (auto i = GetInterface())
			i->ClearObstructions(g_pluginName);
	}

	/// @brief Whether nothing blocks sight between two points, other than the references given, e.g. to avoid a camera angle behind a wall.
	/// @param around Any reference in the world to look in, usually the subject.
	inline bool IsLineClear(RE::TESObjectREFR* around, const RE::NiPoint3& from, const RE::NiPoint3& to, std::initializer_list<const RE::TESObjectREFR*> ignore = {})
	{
		auto i = GetInterface();
		return i ? i->IsLineClear(around, &from, &to, ignore.begin(), static_cast<std::uint32_t>(ignore.size())) : true;
	}

	/// @brief Whether an actor is lying down, e.g. in a bed: their head is less than 20 units above their pelvis. Body framing then measures
	/// them from feet to head instead of from the floor up, so use this to pick a view that fits.
	inline bool IsLyingDown(RE::TESObjectREFR* actor)
	{
		constexpr float LYING_HEIGHT = 20.0f;
		const auto      head         = actor ? actor->GetNodeByName("NPC Head [Head]") : nullptr;
		const auto      pelvis       = actor ? actor->GetNodeByName("NPC Pelvis [Pelv]") : nullptr;
		return head && pelvis && head->world.translate.z - pelvis->world.translate.z < LYING_HEIGHT;
	}

	/// @brief RAII wrapper for when any plugin's session begins, ends, or changes subject. Called immediately, before the frame is drawn.
	/// @note context is the session's, see CameraSessionOptions::context.
	class CameraEventListener
	{
	public:
		using Callback = std::function<void(CameraEvent event, const char* context)>;

		CameraEventListener() = default;
		explicit CameraEventListener(Callback a_cb) :
			_callback(std::move(a_cb))
		{
			if (auto i = GetInterface())
				i->AddCameraListener(this, &CameraEventListener::Dispatch);
		}
		~CameraEventListener()
		{
			if (_callback)
				if (auto i = GetInterface())
					i->RemoveCameraListener(this);
		}

		CameraEventListener(const CameraEventListener&)            = delete;
		CameraEventListener& operator=(const CameraEventListener&) = delete;

	private:
		static void Dispatch(int event, const char* context, void* userdata)
		{
			static_cast<CameraEventListener*>(userdata)->_callback(static_cast<CameraEvent>(event), context);
		}
		Callback _callback;
	};
}
