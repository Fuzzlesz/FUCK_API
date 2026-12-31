#pragma once
#include "FUCK_API.h"

// ==================================================
// [ OPTIONAL ] CAMERA (API v7+)
// ==================================================
//
// Moves the game's camera with FUCK's shared controls, which always need Ctrl or RB held:
//   Ctrl + WASD/QE/RF          pan, orbit, pitch
//   Ctrl + Shift + WASD/QE/RF  zoom, FOV, roll, pitch
//   Middle-drag                pan (Ctrl: pitch, Ctrl+Shift: roll, +Right: orbit)
//   Ctrl (+Shift) + Scroll     zoom (FOV)
//   RB + sticks / triggers     pan, orbit, zoom, FOV (RB+LB: roll, pitch)
//   Right-drag, RB + X/Y       turn the subject
//
// While the controls are in use, FUCK keeps their input from the game so the two don't both act on it. It holds:
//   - the middle or right mouse button, or RB, while held. A quick tap of RB still reaches the game, so menus keep their bumper
//   - Ctrl, but only together with the camera's keys or the wheel
// Ctrl and Shift on their own still reach the game, so other mods' shortcuts keep working.
//
// One plugin owns the camera at a time, through a session over one of three bases:
//   kOffset       A camera the game holds still, e.g. RaceMenu's. FUCK's moves are offsets on it.
//   kThirdPerson  The player's third-person camera, e.g. in the inventory. Fixed where it is when the session
//                 begins, and kept there while time runs (Skyrim Souls). SmoothCam is paused for the session, and
//                 handed back where it would have the camera, rather than easing there from the session's view.
//   kFree         The game's free camera, entered for the session and left after.
//
// kOffset and kThirdPerson (the offset bases) are driven by the client each frame, from wherever the
// game moves its camera: RevertCamera() before, UpdateCamera() after. kFree drives itself.
//
// A newer session ends the current one, unless that one is kResumable: then it's paused, and resumes
// as it was left once the newer one ends.
//
// Get the camera ready before beginning (e.g. switching to third person), and undo your own changes
// after ending, as FUCK restores only what it changed: its offsets, the FOV, and the base.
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
	/// @brief What a camera event reports, see CameraEventListener.
	enum class CameraEvent : int
	{
		kBegan,          // a session took the camera
		kEnded,          // a session gave it up. A client starting over ends then begins in one go, so react to what begins instead
		kSubjectChanged  // the running session shows someone else, see SetCameraSubject()
	};

	enum class CameraBase
	{
		kOffset,      // A camera the game holds still, e.g. a menu's, with FUCK's moves as offsets on it
		kFree,        // The game's free camera, entered when the session begins and left when it ends
		kThirdPerson  // The player's third-person camera, fixed where it is when the session begins and kept there while time runs.
		              // SmoothCam is paused, and the subject turns by its heading, so restore the heading after ending
	};

	enum class CameraSessionFlags : int
	{
		// Next bit: 24
		kNone             = 0,

		// The session and the game
		kBlockControls    = 1 << 0,  // The game gets no input. FUCK's controls and hotkeys still work
		kDisableSaving    = 1 << 1,  // Saving is off for the session, so a save can't catch the camera mid-move. As Photo Mode does
		kFreezeTime       = 1 << 2,  // Soft pause, so the world holds still for the session
		kResumable        = 1 << 8,  // A newer session pauses this one instead of ending it, and it resumes when that one ends
		kRunEffects       = 1 << 23, // Advance the subject's visual effects while a menu pauses or freezes the world
		kRunPhysics       = 1 << 10, // FSMP and CBPC physics keep moving while the game is paused, e.g. by a menu. Does nothing without either
		kHideObstructions = 1 << 17, // What stands between the camera and the subject is hidden while it's in the way, and brought back after, and as the session pauses or ends. The subject, their horse, whoever's framed with them, and anyone they hold stay
		kHoldHeadStill    = 1 << 19, // The subject's head doesn't turn to look at anyone or anything, e.g. round at the camera as they face it. Back as it was as the session pauses or ends, and moved over with SetCameraSubject()

		// Controls
		kPivotAtCamera    = 1 << 3,  // Orbit turns the camera in place instead of circling the subject
		kZoomAcceleration = 1 << 4,  // Held zoom speeds up, for crossing long distances
		kPresetHotkeys    = 1 << 5,  // Ctrl+1-9 loads the preset bound to that number. Numbers are bound in the presets list
		kNoKeyboard       = 1 << 9,  // No Ctrl+WASD/QE/RF, for menus that use those keys themselves. The mouse and gamepad controls stay
		kNoTurning        = 1 << 12, // Right-drag and RB+X/Y don't turn the subject, e.g. for one seated or at a chest, where turning would look wrong
		kNoModifier       = 1 << 20, // The keyboard's camera keys and the wheel work without Ctrl, Shift still giving the second set. They're kept from the game while held. Ctrl+1-9 presets and the middle-drag moves still use Ctrl
		kInstantMoves     = 1 << 18, // What the client asks for lands at once rather than easing: SetCameraOffsets(), LoadCameraPreset(), SetCameraBodyFraming(), and SetCameraSubject(), for a client easing or cutting the camera itself. The shared controls still ease with Cinematic, and kFollowPose still eases

		// Where the camera starts
		kFaceCamera       = 1 << 6,  // The subject turns to face the camera as the session begins
		kCameraToFront    = 1 << 13, // Third-person base: the camera starts round at the subject's front, the mirror of kFaceCamera, or looking down along them from their feet when lying down (IsLyingDown)
		kFreshBase        = 1 << 15, // Third-person base: the camera starts afresh behind the subject, or in front with kCameraToFront, rather than from where the game's camera was, so neither how the player was looking nor another mod's camera (a conversation camera) carries over. Body framing sets the distance
		kRememberCamera   = 1 << 7,  // Offset bases: the camera is saved for the context as the session ends, and the next session in that context opens on it. The subject's facing isn't kept, without kRememberFacing
		kRememberFacing   = 1 << 14, // With kRememberCamera: how the subject was turned is kept too, relative to the camera, and they're turned back to it. It wins over kFaceCamera
		kStartFromView    = 1 << 21, // The session opens on the view last shown, another session's or the game's own (a conversation camera's), so a handover doesn't jump, even if the client moved the camera to set up. It then eases into its starting FOV, and its framing with startFramed, which are what ResetCamera() goes back to. Wins over kRememberCamera. A client beginning again over the view it showed (showing someone else) cuts instead
		kContinueView     = 1 << 22, // Offset bases, over a kResumable session on the same subject and base: carries on its camera exactly, its framing, part and FOV, and how it holds it, its kFrameUpperBody, kFollowPose, kNoTurning, kHoldHeadStill and kHideObstructions in place of this session's, with the subject left facing as they are and what it hid kept hidden, so the handover can't be seen. As it ends, that session opens on the view this one shows, as kStartFromView would, easing into its own starting framing and FOV, and the subject's turned back to how that session had them. Wins over kStartFromView, kRememberCamera, startFramed and kFaceCamera. Otherwise the session begins as without it

		// Body framing
		kFollowPose       = 1 << 11, // Offset bases: a framed body whose height changes (standing up from a kneel, sitting) is framed again, easing over
		kFrameUpperBody   = 1 << 16  // Offset bases: body framing takes in the upper body, from the waist to the top of the head, rather than head to toe
	};

	inline CameraSessionFlags  operator|(CameraSessionFlags a, CameraSessionFlags b) { return static_cast<CameraSessionFlags>(static_cast<int>(a) | static_cast<int>(b)); }
	inline bool                operator&(CameraSessionFlags a, CameraSessionFlags b) { return (static_cast<int>(a) & static_cast<int>(b)) != 0; }
	inline CameraSessionFlags& operator|=(CameraSessionFlags& a, CameraSessionFlags b) { return a = a | b; }

	/// @brief Where the camera is and where it's looking. Angles in radians, FOV in degrees.
	/// @note Pitch and yaw follow the free camera's own convention, and roll turns the view around where it looks.
	struct CameraPose
	{
		RE::NiPoint3 position{ 0.0f, 0.0f, 0.0f };
		float        pitch = 0.0f;
		float        yaw   = 0.0f;
		float        roll  = 0.0f;
		float        fov   = 0.0f;
	};

	/// @brief A screen area from -1 to 1 on each axis, X right and Y up.
	struct CameraScreenRect
	{
		float centreX    = 0.0f;
		float centreY    = 0.0f;
		float halfHeight = 1.0f;
	};

	/// @brief Filled by the client each frame, in OnCameraUpdate().
	struct CameraControlState
	{
		bool inputAllowed   = true;   // false drops queued input and waits for buttons to be released
		bool mouseLocked    = false;  // true while the mouse is over your own UI, and through a press begun there, so the camera leaves the mouse alone. Set it on hover, not on the press, as FUCK decides whether a press is the camera's as it lands, before your next update
		bool gamepadBlocked = false;  // true while you use the gamepad for your own controls, so the camera ignores it
		bool uiShown        = true;   // false while the client's UI is hidden, so FUCK ignores ImGui hovering and the camera keeps the mouse
		bool cameraMoves    = true;   // false turns off the controls that move the camera, on every device. Turning the subject still works. E.g. for a client offering sliders instead
	};

	/// @brief Axes from -1 to 1, for clients that drive the camera with controls of their own.
	struct CameraMove
	{
		float panX  = 0.0f;
		float panZ  = 0.0f;
		float zoom  = 0.0f;
		float orbit = 0.0f;
	};

	/// @brief CameraMove with every control, for MoveCamera(). Axes from -1 to 1, fov widening.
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
	/// Translate X is right, Y forward and Z up, in game units. Angles in radians, FOV in degrees (0 for unchanged).
	struct CameraOffsets
	{
		RE::NiPoint3 translate{ 0.0f, 0.0f, 0.0f };
		float        orbit = 0.0f;
		float        pitch = 0.0f;
		float        roll  = 0.0f;
		float        fov   = 0.0f;
	};

	/// @brief Implement this to own a camera session.
	/// @note Its methods never change, as FUCK can't call a method an older client was built without.
	class ICameraClient
	{
	public:
		virtual ~ICameraClient() = default;

		/// @brief Called each frame before the camera moves: by UpdateCamera() for the offset bases, by the free camera for kFree.
		/// Fill in the state, and call MoveCamera() for any controls of your own.
		virtual void OnCameraUpdate(CameraControlState&, float) {}

		/// @brief Asked only when a scroll is about to zoom, so a costly check is fine here.
		virtual bool IsCameraScrollBlocked() { return false; }

		/// @brief Another plugin began a session, so this one has ended and the camera was reset.
		virtual void OnCameraTakenOver() {}

		/// @brief The position about to be rendered, after FUCK's own moves. Change it to move the camera there instead.
		/// @note Called whenever the game asks for the camera's position, which can be more than once a frame.
		virtual void OnCameraFinalPosition(RE::NiPoint3&) {}

		/// @brief kResumable: another plugin began a session, so this one is paused beneath it and the camera is put back where the game placed it.
		/// Driving calls do nothing until it resumes, but it can still be ended.
		virtual void OnCameraPaused() {}

		/// @brief The session that paused this one has ended and its camera is back, so this one carries on where it was left.
		virtual void OnCameraResumed() {}
	};

	struct CameraSessionOptions
	{
		std::uint32_t  size    = sizeof(CameraSessionOptions);  // Lets later versions add options, leave as is
		ICameraClient* client  = nullptr;
		const char*    context = nullptr;  // Names the offset-base presets and remembered camera this session uses. nullptr for this plugin's name. FUCK keeps its own copy
		CameraBase     base    = CameraBase::kOffset;
		RE::Actor*     subject = nullptr;  // Orbited, framed and turned. nullptr for the player

		CameraSessionFlags flags = CameraSessionFlags::kNone;

		// Offset bases: begin with the subject's whole body framed into this area at once, rather than swooping in.
		// With kRememberCamera, a remembered camera that was framed is framed into this area, its moves kept on top
		bool             startFramed   = false;
		CameraScreenRect framingRect;
		float            framingMargin = 0.0f;  // 0 for FUCK's default room around the body. See SetCameraBodyFraming()

		// Framed alongside the subject, so both fit the framing area side by side. Never orbited or turned. nullptr for none
		RE::Actor* alsoFramed = nullptr;

		// Offset bases: the FOV the session opens at, in degrees, which ResetCamera() goes back to. A remembered camera opens at it too, changed as that session changed its FOV. 0 for the game's.
		// With startFramed, it's applied together with the framing, once the body can be measured, so it never narrows the view before the camera's framed
		float startFov = 0.0f;

		// Offset bases: radians the base camera looks down on the subject, up with less than 0, the framing still fitting them from there.
		// It's part of the base, so ResetCamera() keeps it
		float startTilt = 0.0f;
	};

	/// @brief What SetCameraStartView() changes, as in CameraSessionOptions.
	struct CameraStartView
	{
		std::uint32_t size = sizeof(CameraStartView);  // Lets later versions add options, leave as is
		float         fov  = 0.0f;                     // degrees, 0 for the game's
		float         tilt = 0.0f;                     // radians, down
	};

	/// @brief One bone of a CameraSubjectPose: the node's name, and the local rotation it's held at, relative to its parent, as the
	/// skeleton's own animation would set it. A bone the subject doesn't have is skipped.
	struct CameraBonePose
	{
		const char*   node = nullptr;  // e.g. "NPC R Hand [RHnd]"
		RE::NiMatrix3 rotate;
	};

	/// @brief Bones of the subject held over whatever they're playing, e.g. a hand raised while the rest idles. Only rotations are set,
	/// so the skeleton keeps its own lengths and scale, and bones left out carry on animating.
	struct CameraSubjectPose
	{
		std::uint32_t         size      = sizeof(CameraSubjectPose);  // Lets later versions add options, leave as is
		std::uint32_t         boneSize  = sizeof(CameraBonePose);     // Lets later versions add to each bone, leave as is
		const CameraBonePose* bones     = nullptr;                    // Copied, so it needn't outlive the call
		std::uint32_t         count     = 0;
		float                 weight    = 1.0f;   // How far over the animation, 0 to 1
		float                 blendTime = 0.25f;  // Seconds to ease in, and back out when cleared
	};

	/// @brief A session's view, from GetCameraView(), to go back to with SetCameraView(), e.g. after a view of the client's own for a while.
	struct CameraView
	{
		std::uint32_t    size = sizeof(CameraView);  // Lets later versions add to it, leave as is
		CameraOffsets    offsets;                    // fov unused, see fovChange
		float            fovChange = 0.0f;           // degrees from the session's starting FOV
		bool             framed    = false;          // the subject's body framed, into framingRect
		CameraScreenRect framingRect;
		float            framingMargin = 0.0f;
		bool             hasFacing     = false;  // the subject's facing, in radians from facing the base camera. false leaves it as it is
		float            facing        = 0.0f;
	};

	enum class CameraSettingsFlags : int
	{
		kNone            = 0,
		kSpeeds          = 1 << 0,  // Per-device speed tabs, under a Camera Feel node
		kSelectDeviceTab = 1 << 1,  // Open on the tab for the device in use. Pass it on the frame your panel opens
		kNoToggles       = 1 << 2   // Leaves out the toggles, so a setting of your own can go between them and the speeds
	};

	inline CameraSettingsFlags  operator|(CameraSettingsFlags a, CameraSettingsFlags b) { return static_cast<CameraSettingsFlags>(static_cast<int>(a) | static_cast<int>(b)); }
	inline bool                 operator&(CameraSettingsFlags a, CameraSettingsFlags b) { return (static_cast<int>(a) & static_cast<int>(b)) != 0; }
	inline CameraSettingsFlags& operator|=(CameraSettingsFlags& a, CameraSettingsFlags b) { return a = a | b; }

	// --------------------------------------------------
	// Sessions
	// --------------------------------------------------

	/// @brief Takes the camera. A session another plugin holds is ended first, or paused if it's kResumable, and its client told.
	/// Beginning again with the same client starts its session over.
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

	/// @brief Whether the client holds the camera now. false while paused.
	inline bool IsCameraSessionActive(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraSessionActive(client) : false;
	}

	/// @brief Whether the client's session is waiting beneath a newer one, see kResumable.
	inline bool IsCameraSessionPaused(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraSessionPaused(client) : false;
	}

	/// @brief Whether the running session shows this actor, as its subject or framed beside them, e.g. to leave them be meanwhile.
	inline bool IsCameraSubject(RE::Actor* actor)
	{
		auto i = GetInterface();
		return i ? i->IsCameraSubject(actor) : false;
	}

	/// @brief Puts the camera back where the game left it. Call before the game moves its camera.
	/// @note Offset bases only. A kFree session drives itself, so this does nothing there.
	/// Needed when the game moves its camera on from where it was last frame, e.g. while easing. UpdateCamera() also puts it back if this wasn't called.
	inline void RevertCamera(ICameraClient* client)
	{
		if (auto i = GetInterface())
			i->RevertCamera(client);
	}

	/// @brief Runs the controls and applies the camera. Call once a frame, after the game moves its camera.
	/// @note Offset bases only. A kFree session drives itself, so this does nothing there.
	/// For kThirdPerson, call it from your menu's update the same as kOffset, since the game's own camera update doesn't run while the game is paused.
	inline void UpdateCamera(ICameraClient* client, float interval)
	{
		if (auto i = GetInterface())
			i->UpdateCamera(client, interval);
	}

	/// @brief Moves the camera at the device's speed settings, scaled by distance and FOV like the shared controls.
	/// @note Only works inside OnCameraUpdate().
	inline void MoveCamera(const CameraMove& move, InputDevice device, float speedMult = 1.0f)
	{
		if (auto i = GetInterface())
			i->MoveCamera(&move, device, speedMult);
	}

	/// @brief As above, with pitch, roll, and FOV too.
	inline void MoveCamera(const CameraMoveEx& move, InputDevice device, float speedMult = 1.0f)
	{
		if (auto i = GetInterface())
			i->MoveCameraEx(&move, device, speedMult);
	}

	/// @brief Clears all offsets and body framing, and puts the FOV back as the session began (see startFov), keeping the session.
	/// Also turns the subject back to how it faced as the session began.
	inline void ResetCamera(ICameraClient* client)
	{
		if (auto i = GetInterface())
			i->ResetCamera(client);
	}

	/// @brief Whether the camera has been moved from where the game puts it, or the subject turned from how it faced as the session began.
	inline bool IsCameraModified(ICameraClient* client)
	{
		auto i = GetInterface();
		return i ? i->IsCameraModified(client) : false;
	}

	/// @brief Changes who the session frames, orbits and turns, and who's framed beside them, e.g. to cut between two speakers. The last
	/// subject is turned back to how they faced, and the camera re-frames, at once with kInstantMoves.
	/// @param subject nullptr for the player.
	/// @param alsoFramed nullptr for none.
	/// @return false if the client's session isn't active.
	inline bool SetCameraSubject(ICameraClient* client, RE::Actor* subject, RE::Actor* alsoFramed = nullptr)
	{
		auto i = GetInterface();
		return i ? i->SetCameraSubject(client, subject, alsoFramed) : false;
	}

	/// @brief Turns the subject to face the camera where it is now, as kFaceCamera does as a session begins, e.g. once a subject who was
	/// moving comes to a stop.
	/// @param afresh Third-person base: the view is also set afresh in front of them, level as kFreshBase sets it, and framed again, e.g.
	/// after a view left looking down from behind.
	/// @return false if the client's session isn't active.
	inline bool FaceCameraSubject(ICameraClient* client, bool afresh = false)
	{
		auto i = GetInterface();
		return i ? i->FaceCameraSubject(client, afresh) : false;
	}

	/// @brief Swoops the camera to frame the subject's whole body into a screen area, or back again.
	/// Already framed, a different area or margin re-frames in place without the swoop, keeping the camera's offsets.
	/// @param rect The part of the screen to frame the body in, e.g. above a menu's bottom bar.
	/// @param margin Optional. The room around the body, as a scale on its height: 1 fits it exactly, larger leaves more room. 0 uses FUCK's default,
	/// which suits most screens, as the area already keeps the body clear of a bottom bar. Pass one only for a deliberately different shot, e.g. a tight portrait.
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

	/// @brief Frames one part of the subject instead of the whole body, e.g. the head or a held item, and orbits round it. Applies while the
	/// body is framed, easing over as framing does.
	/// @param node A node on the subject, e.g. "NPC Head [Head]". nullptr or empty frames the whole body again.
	/// @param size The part's height to frame, in game units. 0 measures what's attached to the node, so a dagger frames close and a
	/// greatsword wide. A missing node, or one with nothing to measure, frames the whole body.
	/// @param sideView Orbit to the side of an off-axis part when changing the framing.
	inline void SetCameraPartFraming(ICameraClient* client, const char* node, float size = 0.0f, bool sideView = false)
	{
		if (auto i = GetInterface())
			i->SetCameraPartFraming(client, node, size, sideView);
	}

	/// @brief Turns kFrameUpperBody on or off for the running session, reframing in place, e.g. when a setting changes.
	inline void SetCameraUpperBody(ICameraClient* client, bool upperBody)
	{
		if (auto i = GetInterface())
			i->SetCameraUpperBody(client, upperBody);
	}

	/// @brief Holds body or part framing, and the base camera's turn, while the subject changes, e.g. while its model is rebuilt in stages,
	/// or a pose eases on. An ease under way finishes. Framing changes made meanwhile (area, upper body, part) wait, and when let go
	/// it reframes for all of them in one move.
	inline void SetCameraFramingHeld(ICameraClient* client, bool held)
	{
		if (auto i = GetInterface())
			i->SetCameraFramingHeld(client, held);
	}

	/// @brief Framing turned on from now starts from the current view, unless that's far off, so the camera doesn't jump, e.g. to hold a
	/// face steady through a menu's own camera moves. It follows the framed part only when SetCameraFramingHeld() lets go, not as the
	/// subject turns or idles. Off, framing places the subject as usual.
	inline void SetCameraFramingKeepsView(ICameraClient* client, bool keep)
	{
		if (auto i = GetInterface())
			i->SetCameraFramingKeepsView(client, keep);
	}

	/// @brief Offset bases: where the camera is heading, which is where it settles once any easing ends.
	inline bool GetCameraOffsets(ICameraClient* client, CameraOffsets& offsets)
	{
		auto i = GetInterface();
		return i ? i->GetCameraOffsets(client, &offsets) : false;
	}

	/// @brief Offset bases: moves the camera there, easing when cinematic as the controls do. For your own sliders: get the offsets, change one value, then set them.
	inline bool SetCameraOffsets(ICameraClient* client, const CameraOffsets& offsets)
	{
		auto i = GetInterface();
		return i ? i->SetCameraOffsets(client, &offsets) : false;
	}

	/// @brief Offset bases: changes the session's startFov and startTilt as it runs, for a client's own settings. A framed camera lands on
	/// them at once, framed afresh at the new FOV and tilt, so a slider dragged shows the result as it goes. ResetCamera() and a new framed
	/// part go back to them from then on.
	inline bool SetCameraStartView(ICameraClient* client, const CameraStartView& view)
	{
		auto i = GetInterface();
		return i ? i->SetCameraStartView(client, &view) : false;
	}

	/// @brief Offset bases: holds bones of the subject in a pose over their animation, easing in over blendTime. A new pose replaces the
	/// last, and nullptr eases it out. Dropped when the session pauses or ends, or the subject changes.
	/// @return false until the session is running, or if it isn't an offset base, so try again next frame.
	inline bool SetCameraSubjectPose(ICameraClient* client, const CameraSubjectPose* pose)
	{
		auto i = GetInterface();
		return i ? i->SetCameraSubjectPose(client, pose) : false;
	}

	/// @brief Offset bases: the view as it's heading, moves still easing in included, and how the subject faces, e.g. to go back to it
	/// with SetCameraView() after a view of the client's own.
	/// @return false until the session is running, or if it isn't an offset base.
	inline bool GetCameraView(ICameraClient* client, CameraView& view)
	{
		auto i = GetInterface();
		return i ? i->GetCameraView(client, &view) : false;
	}

	/// @brief Offset bases: goes back to a view from GetCameraView(), the subject turned back to its facing too, if it has one.
	/// @param eased Eases there, as the camera's moves do, or lands at once, e.g. just before EndCameraSession(), so a kRememberCamera
	/// session keeps this view.
	/// @return false until the session is running, or if it isn't an offset base.
	inline bool SetCameraView(ICameraClient* client, const CameraView& view, bool eased = true)
	{
		auto i = GetInterface();
		return i ? i->SetCameraView(client, &view, eased) : false;
	}

	/// @brief Offset bases: turns the subject to face a way, in radians from facing the base camera, 0 facing it as kFaceCamera turns
	/// them, e.g. as the offsets are cleared, so they face where the camera's going rather than where it is.
	/// @param eased Turns them over a moment, or at once with kInstantMoves, let go if anything else turns them meanwhile.
	/// @return false until the session is running, or if it isn't an offset base.
	inline bool SetCameraSubjectYaw(ICameraClient* client, float yaw, bool eased = true)
	{
		auto i = GetInterface();
		return i ? i->SetCameraSubjectYaw(client, yaw, eased) : false;
	}

	/// @brief Offset bases: eases from the view last on screen, whoever's it was, to wherever this session has the camera, its FOV included.
	/// Call it as the camera underneath jumps, e.g. a menu re-aiming its own, or once this session resumes after another's.
	/// With no session, it eases to the game's camera instead, e.g. after EndCameraSession(), or as the game's about to jump. Not in VR.
	/// @param seconds How long it takes. The session's own moves and framing carry on meanwhile.
	/// @return false while another plugin's session runs, with kInstantMoves, or if nothing's been on screen in the last half a second.
	inline bool EaseCamera(ICameraClient* client, float seconds = 0.4f)
	{
		auto i = GetInterface();
		return i ? i->EaseCamera(client, seconds) : false;
	}

	/// @brief Forgets the camera kRememberCamera kept, so the next session opens on its starting framing, e.g. for a reset button. A
	/// session open in the context still keeps its own camera as it ends.
	/// @param context The sessions' context, nullptr for this plugin's name.
	inline void ForgetRememberedCamera(const char* context = nullptr)
	{
		if (auto i = GetInterface())
			i->ForgetRememberedCamera(context ? context : g_pluginName);
	}

	/// @brief Where the camera is now, including any moves still easing in, or a pose set and still to land.
	/// @note Offset bases give it in the base camera's space.
	inline bool GetCameraPose(ICameraClient* client, CameraPose& pose)
	{
		auto i = GetInterface();
		return i ? i->GetCameraPose(client, &pose) : false;
	}

	/// @brief Puts the camera there at once, clearing offsets and body framing.
	/// @note A pose with fov 0 keeps the current FOV. Offset bases land on it at the next update, as offsets from the base then, so a
	/// base that moves (RaceMenu's camera) carries it along after.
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
	// Offset-base presets are relative to the session's camera, so each context keeps its own in one file (camera\still\<context>.json),
	// the context being the plugin's name unless the session names another. They hold the offsets and the subject's facing.
	// kFree presets are world poses, so every free-camera session shares them, one file each (camera\free\). They hold the pose,
	// and optionally where the subject stands and faces, which is only restored while that cell is loaded.

	/// @brief Saves the camera as it stands, replacing a preset of the same name.
	/// @param name nullptr or empty for the next free "Preset N".
	/// @param withSubject kFree only: also keep where the subject stands.
	inline bool SaveCameraPreset(ICameraClient* client, const char* name, bool withSubject = false)
	{
		auto i = GetInterface();
		return i ? i->SaveCameraPreset(client, name, withSubject) : false;
	}

	/// @brief Eases to an offset-base preset when cinematic, or jumps to a kFree one.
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
	/// Picking a preset loads it. With kPresetHotkeys, Ctrl+1-9 over an open list's entry gives it that shortcut, and Ctrl+0 clears it.
	/// @param width The rows' width, or 0 for the space available.
	/// @return true if a preset was loaded.
	inline bool DrawCameraPresets(ICameraClient* client, float width = 0.0f)
	{
		auto i = GetInterface();
		return i ? i->DrawCameraPresets(client, width) : false;
	}

	/// @brief The camera's settings, saved by FUCK as they change: cinematic movement, inverted tilt and turning, then the speeds
	/// under their own node with kSpeeds. To put a setting of your own between, draw it after one call without kSpeeds, then call
	/// again with kSpeeds and kNoToggles.
	/// @return true if anything changed.
	inline bool DrawCameraSettings(CameraSettingsFlags flags = CameraSettingsFlags::kNone)
	{
		auto i = GetInterface();
		return i ? i->DrawCameraSettings(static_cast<int>(flags)) : false;
	}

	/// @brief A help marker listing the controls for the device in use.
	/// @param flags The flags your session begins with, so the help matches it even while no session runs. With kNoKeyboard the keyboard's controls are left out.
	/// @param extraKBM, extraGP Text added after the camera controls, for shortcuts of your own.
	inline void DrawCameraHelpMarker(CameraSessionFlags flags = CameraSessionFlags::kNone, const char* extraKBM = nullptr, const char* extraGP = nullptr)
	{
		if (auto i = GetInterface())
			i->DrawCameraHelpMarker(static_cast<int>(flags), extraKBM, extraGP);
	}

	// --------------------------------------------------
	// Obstructions and sight
	// --------------------------------------------------

	/// @brief Hides what stands between the game's camera and an actor, for a plugin placing the camera without a session (a session sets
	/// kHideObstructions instead). Call each frame once the camera's placed, then ClearObstructions() when done.
	/// @note One plugin or session hides at a time, and another starting brings back what the first hid.
	inline void UpdateObstructions(RE::Actor* subject, float interval, RE::Actor* alsoFramed = nullptr, bool upperBody = false)
	{
		if (auto i = GetInterface())
			i->UpdateObstructions(g_pluginName, subject, alsoFramed, interval, upperBody);
	}

	/// @brief Brings back everything this plugin hid with UpdateObstructions().
	inline void ClearObstructions()
	{
		if (auto i = GetInterface())
			i->ClearObstructions(g_pluginName);
	}

	/// @brief Whether nothing with collision that blocks sight lies between two points, besides the references given, e.g. to choose a
	/// camera angle that isn't up against a wall or a counter.
	/// @param around Any reference in the world to look in, usually the subject.
	inline bool IsLineClear(RE::TESObjectREFR* around, const RE::NiPoint3& from, const RE::NiPoint3& to, std::initializer_list<const RE::TESObjectREFR*> ignore = {})
	{
		auto i = GetInterface();
		return i ? i->IsLineClear(around, &from, &to, ignore.begin(), static_cast<std::uint32_t>(ignore.size())) : true;
	}

	/// @brief Whether an actor is lying down, e.g. in a bed: their head less than 20 units above their pelvis. Body framing then measures them
	/// along their length, from the feet to the top of the head, rather than up from the floor, so check this to choose a view that suits it.
	inline bool IsLyingDown(RE::TESObjectREFR* actor)
	{
		constexpr float LYING_HEIGHT = 20.0f;
		const auto      head   = actor ? actor->GetNodeByName("NPC Head [Head]") : nullptr;
		const auto      pelvis = actor ? actor->GetNodeByName("NPC Pelvis [Pelv]") : nullptr;
		return head && pelvis && head->world.translate.z - pelvis->world.translate.z < LYING_HEIGHT;
	}

	/// @brief RAII wrapper for hearing when a camera session begins, ends or changes its subject, from any plugin. Called at once, from
	/// inside the call that caused it, so a scene that follows the camera can change before the frame is drawn.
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
