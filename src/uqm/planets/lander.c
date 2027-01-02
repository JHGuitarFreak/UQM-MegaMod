//Copyright Paul Reiche, Fred Ford. 1992-2002

/*
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#include "lander.h"

#include "lifeform.h"
#include "scan.h"
#include "../cons_res.h"
#include "../controls.h"
#include "../colors.h"
#include "../process.h"
#include "../units.h"
#include "../gamestr.h"
#include "../nameref.h" 
#include "../resinst.h"
#include "../setup.h"
#include "../setupmenu.h"
#include "../sounds.h"
#include "../element.h"
#include "libs/graphics/gfx_common.h"
#include "libs/graphics/drawable.h"
#include "libs/mathlib.h"
#include "libs/log.h"
#include "options.h"
#include "uqm/menustat.h"
#include "../util.h"
#include "libs/gfxlib.h"
#include "libs/graphics/widgets.h"
#include "uqm/shipcont.h"
#include "libs/inplib.h"
#include "uqm/init.h"

//define SPIN_ON_LAUNCH to let the planet spin while
// the lander animation is playing
#define SPIN_ON_LAUNCH

// PLANET_SIDE_RATE governs how fast the lander,
// bio and planet effects will be
// We're using the 3DO speed, which is 35 FPS
// The PC speed was 30 FPS.
// Remember that all values need to evenly divide
// ONE_SECOND.
// I did my own testing using DOSBox
// comparing speeds frame-by-frame and I came
// up with 42 FPS. Can be changed later if it
// causes any trouble.
#define PLANET_SIDE_RATE (ONE_SECOND / 42)


// This is a derived type from INPUT_STATE_DESC.
typedef struct LanderInputState LanderInputState;
struct LanderInputState {
	// Fields required by DoInput()
	BOOLEAN (*InputFunc) (LanderInputState *pMS);

	BOOLEAN Initialized;
	TimeCount NextTime;
			// Frame rate control
};

FRAME LanderFrame[7];
BYTE LanderUpgradesFlag;
static SOUND LanderSounds;
MUSIC_REF LanderMusic;
static CONTEXT PCLanderContext;
static CONTEXT LanderContext;
static MUSIC_REF OrbitMusic[NUM_ORBIT_THEMES];

LIFEFORM_DESC CreatureData[] =
{
	{SPEED_MOTIONLESS | DANGER_HARMLESS, MAKE_BYTE (1, 1)},
			// Roto-Dendron
	{SPEED_MOTIONLESS | DANGER_HARMLESS, MAKE_BYTE (6, 1)},
			// Macrocillia
	{SPEED_MOTIONLESS | DANGER_WEAK, MAKE_BYTE (3, 1)},
			// Splort Wort
	{SPEED_MOTIONLESS | DANGER_NORMAL, MAKE_BYTE (5, 3)},
			// Whackin' Bush
	{SPEED_MOTIONLESS | DANGER_HARMLESS, MAKE_BYTE (2, 10)},
			// Slot Machine Tree
	{BEHAVIOR_UNPREDICTABLE | SPEED_SLOW | DANGER_HARMLESS,
			MAKE_BYTE (1, 2)},
			// Neon Worm
	{BEHAVIOR_FLEE | AWARENESS_MEDIUM | SPEED_SLOW | DANGER_HARMLESS,
			MAKE_BYTE (8, 5)},
			// Stiletto Urchin
	{BEHAVIOR_HUNT | AWARENESS_LOW | SPEED_SLOW | DANGER_WEAK,
			MAKE_BYTE (2, 2)},
			// Deluxe Blob
	{BEHAVIOR_UNPREDICTABLE | SPEED_SLOW | DANGER_NORMAL,
			MAKE_BYTE (3, 8)},
			// Glowing Medusa
	{BEHAVIOR_HUNT | AWARENESS_MEDIUM | SPEED_SLOW | DANGER_MONSTROUS,
			MAKE_BYTE (10, 15)},
			// Carousel Beast
	{BEHAVIOR_HUNT | AWARENESS_MEDIUM | SPEED_MEDIUM | DANGER_WEAK,
			MAKE_BYTE (3, 3)},
			// Mysterious Bees
	{BEHAVIOR_FLEE | AWARENESS_MEDIUM | SPEED_MEDIUM | DANGER_HARMLESS,
			MAKE_BYTE (2, 1)},
			// Hopping Blobby
	{BEHAVIOR_UNPREDICTABLE | SPEED_MEDIUM | DANGER_WEAK,
			MAKE_BYTE (2, 2)},
			// Blood Monkey
	{BEHAVIOR_HUNT | AWARENESS_HIGH | SPEED_MEDIUM | DANGER_NORMAL,
			MAKE_BYTE (4, 6)},
			// Yompin Yiminy
	{BEHAVIOR_UNPREDICTABLE | SPEED_MEDIUM | DANGER_MONSTROUS,
			MAKE_BYTE (9, 12)},
			// Amorphous Trandicula
	{BEHAVIOR_HUNT | AWARENESS_HIGH | SPEED_FAST | DANGER_WEAK,
			MAKE_BYTE (3, 1)},
			// Crazy Weasel
	{BEHAVIOR_FLEE | AWARENESS_HIGH | SPEED_FAST | DANGER_HARMLESS,
			MAKE_BYTE (1, 1)},
			// Merry Whumpet
	{BEHAVIOR_HUNT | AWARENESS_LOW | SPEED_FAST | DANGER_NORMAL,
			MAKE_BYTE (7, 8)},
			// Fungal Squid
	{BEHAVIOR_FLEE | AWARENESS_HIGH | SPEED_FAST | DANGER_WEAK,
			MAKE_BYTE (15, 2)},
			// Penguin Cyclops
	{BEHAVIOR_FLEE | AWARENESS_LOW | SPEED_FAST | DANGER_WEAK,
			MAKE_BYTE (1, 1)},
			// Chicken
	{BEHAVIOR_UNPREDICTABLE | SPEED_SLOW | DANGER_WEAK, MAKE_BYTE (6, 2)},
			// Bubble Vine
	{BEHAVIOR_FLEE | AWARENESS_HIGH | SPEED_SLOW | DANGER_WEAK,
			MAKE_BYTE (4, 2)},
			// Bug-Eyed Bait
	{SPEED_MOTIONLESS | DANGER_WEAK, MAKE_BYTE (8, 5)},
			// Goo Burger

	{SPEED_MOTIONLESS | DANGER_MONSTROUS, MAKE_BYTE (1, 1)},
			// Evil One
	{BEHAVIOR_UNPREDICTABLE | SPEED_SLOW | DANGER_HARMLESS,
			MAKE_BYTE (0, 1)},
			// Brainbox Bulldozers
	{BEHAVIOR_HUNT | AWARENESS_HIGH | SPEED_FAST | DANGER_MONSTROUS,
			MAKE_BYTE (15, 15)},
			// Zex's Beauty
};

extern PRIM_LINKS DisplayLinks;

#define DAMAGE_CYCLE 6
// XXX: There are actually only 9 explosion images.
//   The last frame is drawn twice.
#define EXPLOSION_LIFE 10
// How long to wait after the lander explodes, so that the full
// gravity of the player's situation sinks in
#define EXPLOSION_WAIT         (ONE_SECOND * 2)
#define EXPLOSION_WAIT_FRAMES  (EXPLOSION_WAIT / PLANET_SIDE_RATE)
// The actual number of frame that the explosion and wait takes is:
//   EXPLOSION_LIFE * 3 + EXPLOSION_WAIT_FRAMES

#define DEATH_EXPLOSION 0

// TODO: redefine these in terms of CONTEXT width/height
#define SURFACE_WIDTH SIS_SCREEN_WIDTH
#define UNSCALED_SURFACE_WIDTH RES_DESCALE (SURFACE_WIDTH)
#define SURFACE_HEIGHT (SIS_SCREEN_HEIGHT - MAP_HEIGHT - MAP_BORDER_HEIGHT)
#define UNSCALED_SURFACE_HEIGHT RES_DESCALE (SURFACE_HEIGHT)

#define REPAIR_LANDER (1 << 7)
#define REPAIR_TRANSITION (1 << 6)
#define KILL_CREW (1 << 5)
#define ADD_AT_END (1 << 4)
#define NO_COLLISION (1 << 3)
#define REPAIR_COUNT (0xf)

#define LANDER_SPEED_DENOM (optLanderView == 0 ? 14 : 10)

static BOOLEAN optEnhancedMsgs = FALSE;
static BOOLEAN optNodeScanner = TRUE;
static int optHazardFade = OPT_PC;

static BYTE lander_flags;
static POINT curLanderLoc;
		
static int test_val;
static int turn_wait;
		// thus named for similar semantics to ELEMENT.turn_wait
static int weapon_wait;
		// semantics similar to STARSHIP.weapon_counter

static BYTE num_crew_rows = 0;
static BYTE num_crew_cols = 0;
static POINT landerUIPoints[4];

// TODO: We may want to make the PLANETSIDE_DESC fields into static vars
static PLANETSIDE_DESC *pPSD;

EXTENT MapSurface;

static POINT lander_autopilot = { -1, -1 };
static BOOLEAN mouse_target = FALSE;
static HELEMENT target_node = NULL;
static BYTE target_node_type = NUM_SCAN_TYPES;

CONTEXT ScanContext;

static void
DrawPlanetAutopilotTarget (void)
{
	POINT target;

	if (!optMouseInput)
		return;

	target.x = ((lander_autopilot.x - curLanderLoc.x))
			+ (MapSurface.width >> 1);
	target.y = ((lander_autopilot.y - curLanderLoc.y))
			+ (MapSurface.height >> 1);

	if (target.x < 0)
		target.x += SCALED_MAP_WIDTH << MAG_SHIFT;
	else if (target.x >= SCALED_MAP_WIDTH << MAG_SHIFT)
		target.x -= SCALED_MAP_WIDTH << MAG_SHIFT;

	if (target_node)
		SetContextForeGroundColor (BRIGHT_GREEN_COLOR);
	else
		SetContextForeGroundColor (TEAL_COLOR);

	DrawAutopilotTarget (target);
}

static void
DrawScanAutopilotTarget (void)
{
	POINT target;
	CONTEXT old_context;

	if (!optMouseInput)
		return;

	old_context = SetContext (ScanContext);

	target.x = lander_autopilot.x >> MAG_SHIFT;
	target.y = lander_autopilot.y >> MAG_SHIFT;

	if (target_node)
		SetContextForeGroundColor (BRIGHT_GREEN_COLOR);
	else
		SetContextForeGroundColor (TEAL_COLOR);

	DrawAutopilotTarget (target);

	SetContext (old_context);
}

static POINT
GetMouseScanCoords (void)
{
	POINT canvas = ScreenToCanvas (ScanContext);
	POINT lander;

	lander.x = canvas.x << MAG_SHIFT;
	lander.y = canvas.y << MAG_SHIFT;

	return lander;
}

static CONTEXT
GetLanderViewContext (void)
{
	switch (optLanderView)
	{
	case 3:
		return ScreenContext;
	case 2:
		return SpaceContext;
	case 0:
		return RadarContext;
	case 1:
	default:
		return PlanetContext;
	}
}

static POINT
GetMousePlanetCoords (void)
{
	POINT lander;
	POINT canvas;

	canvas = ScreenToCanvas (GetLanderViewContext ());

	lander.x = (canvas.x - (MapSurface.width >> 1)) + curLanderLoc.x;
	lander.y = (canvas.y - (MapSurface.height >> 1)) + curLanderLoc.y;

	return lander;
}

static void
KillAutopilot (void)
{
	mouse_target = FALSE;
	lander_autopilot = MAKE_POINT (-1, -1);
	target_node = NULL;
	target_node_type = NUM_SCAN_TYPES;
}

static void
CalculateAutopilot (BOOLEAN *turn_left, BOOLEAN *turn_right, BOOLEAN *thrust)
{
	POINT lander_pos, target_pos;
	SIZE dx, dy;
	SIZE distance, ship_perimeter;
	COUNT desired_facing, current_facing;
	int facing_diff;
	RECT ship_rect;

	if (!optMouseInput || !mouse_target || !pPSD->crew_left ||
			CurrentInputState.key[PlayerControls[0]][KEY_ESCAPE] ||
			CurrentInputState.key[PlayerControls[0]][KEY_SPECIAL] ||
			CurrentInputState.key[PlayerControls[0]][KEY_LEFT] ||
			CurrentInputState.key[PlayerControls[0]][KEY_RIGHT] ||
			CurrentInputState.key[PlayerControls[0]][KEY_THRUST] ||
			CurrentInputState.key[PlayerControls[0]][KEY_UP])
	{
		KillAutopilot ();
		return;
	}

	lander_pos = curLanderLoc;

	if (target_node && target_node_type == BIOLOGICAL_SCAN)
	{
		ELEMENT *ElementPtr;
		LockElement (target_node, &ElementPtr);

		lander_autopilot = ElementPtr->next.location;
		
		UnlockElement (target_node);
	}

	target_pos = lander_autopilot;

	GetFrameRect (LanderFrame[0], &ship_rect);

	ship_perimeter = (ship_rect.extent.width + ship_rect.extent.height) >> 1;

	dx = target_pos.x - lander_pos.x;
	dy = target_pos.y - lander_pos.y;

	if (dx < -(SCALED_MAP_WIDTH << (MAG_SHIFT - 1)))
		dx += SCALED_MAP_WIDTH << MAG_SHIFT;
	else if (dx > (SCALED_MAP_WIDTH << (MAG_SHIFT - 1)))
		dx -= SCALED_MAP_WIDTH << MAG_SHIFT;

	distance = sqrt (dx * dx + dy * dy);

	if (distance < (ship_perimeter - RES_SCALE (8)))
	{
		KillAutopilot ();
		return;
	}

	desired_facing = ANGLE_TO_FACING (ARCTAN (dx, dy));
	current_facing = GetFrameIndex (LanderFrame[0]);
	facing_diff = NORMALIZE_FACING (desired_facing - current_facing);

	if (abs (facing_diff) <= 1)
	{
		*turn_left = FALSE;
		*turn_right = FALSE;
	}
	else if (facing_diff <= 8)
		*turn_right = TRUE;
	else
		*turn_left = TRUE;

	if (abs (facing_diff) <= 4 || !(turn_left || turn_right))
		*thrust = TRUE;
	else
		*thrust = FALSE;
}

static void
LanderFaceCursor (BOOLEAN *turn_left, BOOLEAN *turn_right, BOOLEAN *thrust,
		BOOLEAN *weapon)
{
	POINT mouse_pos;
	SIZE dx, dy;
	COUNT desired_facing, current_facing;
	int facing_diff;

	if (!optMouseInput || !pPSD->crew_left ||
		CurrentInputState.key[PlayerControls[0]][KEY_ESCAPE] ||
		CurrentInputState.key[PlayerControls[0]][KEY_SPECIAL] ||
		CurrentInputState.key[PlayerControls[0]][KEY_LEFT] ||
		CurrentInputState.key[PlayerControls[0]][KEY_RIGHT] ||
		CurrentInputState.key[PlayerControls[0]][KEY_UP])
	{
		return;
	}

	if (optLanderView)
		mouse_pos = GetMousePlanetCoords ();
	else
		mouse_pos = GetMouseScanCoords ();

	dx = mouse_pos.x - curLanderLoc.x;
	dy = mouse_pos.y - curLanderLoc.y;

	desired_facing = ANGLE_TO_FACING (ARCTAN (dx, dy));
	current_facing = GetFrameIndex (LanderFrame[0]);
	facing_diff = NORMALIZE_FACING (desired_facing - current_facing);

	if (abs (facing_diff) <= 1)
	{
		*turn_left = FALSE;
		*turn_right = FALSE;
	}
	else if (facing_diff <= 8)
		*turn_right = TRUE;
	else
		*turn_left = TRUE;

	if (CurrentInputState.menu[MOUSE_BTN_LEFT])
		*thrust = TRUE;
	else
		*thrust = FALSE;

	if (CurrentInputState.menu[MOUSE_BTN_RIGHT])
		*weapon = TRUE;
	else
		*weapon = FALSE;
}

static HELEMENT
FindNearestNode (POINT pos)
{
	ELEMENT *ElementPtr;
	HELEMENT hElement, hNextElement;
	HELEMENT node = NULL;

	for (hElement = GetHeadElement (); hElement; hElement = hNextElement)
	{
		BYTE scan;
		POINT position;
		SIZE dx, dy, dist, threshold;

		LockElement (hElement, &ElementPtr);
		hNextElement = GetSuccElement (ElementPtr);

		scan = LOBYTE (ElementPtr->scan_node);

		if (scan == BIOLOGICAL_SCAN)
			threshold = RES_SCALE (10);
		else
			threshold = RES_SCALE (4);

		position = ElementPtr->next.location;

		dx = position.x - pos.x;
		dy = position.y - pos.y;

		dist = sqrt (dx * dx + dy * dy);

		if (dist < threshold)
			node = hElement;

		UnlockElement (hElement);
	}

	return node;
}

static void SetAutoPilot (HELEMENT hNode, POINT pt)
{
	ELEMENT *ElementPtr;

	KillAutopilot ();

	if (!hNode)
	{
		lander_autopilot = pt;
		mouse_target = TRUE;
		return;
	}

	FlushInput ();

	LockElement (hNode, &ElementPtr);

	target_node = hNode;
	lander_autopilot = ElementPtr->next.location;
	mouse_target = TRUE;
	target_node_type = LOBYTE (ElementPtr->scan_node);

	UnlockElement (hNode);
}

#define ON_THE_GROUND 0

#ifndef MAX
#define MAX(a,b) (((a) > (b)) ? (a) : (b))
#endif

static void
AddNodeHelper (ELEMENT *ElementPtr)
{
	PRIMITIVE *pPrim;
	STAMP helper;
	POINT stampLoc, helperLoc, center;
	float k, leg_x, leg_y, sqr_hyp, scan_radius;
	RECT ctx_r;

	if (!(ElementPtr->state_flags & APPEARING))
		return;

	pPrim = &DisplayArray[ElementPtr->PrimIndex];
	stampLoc = pPrim->Object.Stamp.origin;

	center.x = MapSurface.width >> 1;
	center.y = MapSurface.height >> 1;

	leg_x = (float)(stampLoc.x - center.x);
	leg_y = (float)(stampLoc.y - center.y);

	sqr_hyp = powf (leg_x, 2.0) + powf (leg_y, 2.0);

	GetContextClipDiRect (&ctx_r, GetLanderViewContext ());
	scan_radius = ((float)ctx_r.extent.height / 2) * 0.90; // Modify this
	k = scan_radius / sqrtf (sqr_hyp);

	if (k < 1.0)
	{
		DrawMode oldDrawMode;

		helperLoc.x = (COORD)(leg_x * k) + center.x;
		helperLoc.y = (COORD)(leg_y * k) + center.y;

		helper.frame = ElementPtr->next.image.frame;
		helper.origin = helperLoc;

		oldDrawMode = SetContextDrawMode (MAKE_DRAW_MODE (DRAW_ADDITIVE,
				MAX ((SWORD)(255 * k), 192)));

		DrawStamp (&helper);
		SetContextDrawMode (oldDrawMode);
	}
}

void
mineral_handling (ELEMENT *ElementPtr)
{
	if (pPSD->NodeScanner == MINERAL_SCAN)
		AddNodeHelper (ElementPtr);
}

void
object_animation (ELEMENT *ElementPtr)
{
	COUNT frame_index, angle;
	PRIMITIVE *pPrim;

	pPrim = &DisplayArray[ElementPtr->PrimIndex];
	if (GetPrimType (pPrim) == STAMPFILL_PRIM)
	{
		if (!ElementPtr->colorCycleIndex)
		{
			SetPrimType (pPrim, STAMP_PRIM);
			if (ElementPtr->hit_points == 0)
			{
				ZeroVelocityComponents (&ElementPtr->velocity);
				pPrim->Object.Stamp.frame =
						SetAbsFrameIndex (pPrim->Object.Stamp.frame, 0);

				PlaySound (
						SetAbsSoundIndex (LanderSounds, LIFEFORM_CANNED),
						NotPositional (), NULL, GAME_SOUND_PRIORITY);
			}

			if (ElementPtr->state_flags & FINITE_LIFE)
			{
				// Special one-time animations for objects
				// Brainbox bulldozers explosion for now
				ElementPtr->turn_wait = MAKE_BYTE (2, 2);
				ZeroVelocityComponents (&ElementPtr->velocity);
				ElementPtr->hit_points = 0;
				pPrim->Object.Stamp.frame =
						SetAbsFrameIndex (pSolarSysState->PlanetSideFrame[2], 0);
				PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_DESTROYED),
						NotPositional (), NULL, GAME_SOUND_PRIORITY + 1);
			}
		}
		else
		{
			SetPrimColor (pPrim, GetColorMapColor (1, 
					pPSD->DamageColors[ElementPtr->colorCycleIndex]));
			ElementPtr->colorCycleIndex--;
		}		
	}

	if (ElementPtr->hit_points && pPSD->NodeScanner == BIOLOGICAL_SCAN)
		AddNodeHelper (ElementPtr);

	if (ElementPtr->mass_points == MAX_SCROUNGED && pPSD->NodeScanner == ENERGY_SCAN)
		AddNodeHelper (ElementPtr);

	frame_index = GetFrameIndex (pPrim->Object.Stamp.frame) + 1;
	if (LONIBBLE (ElementPtr->turn_wait))
		--ElementPtr->turn_wait;
	else
	{
		ElementPtr->turn_wait += HINIBBLE (ElementPtr->turn_wait);

		pPrim->Object.Stamp.frame =
				IncFrameIndex (pPrim->Object.Stamp.frame);
		
		if (!(frame_index & 3) && ElementPtr->hit_points)
		{
			BYTE index;
			COUNT speed;

			index = ElementPtr->mass_points & ~CREATURE_AWARE;
			speed = CreatureData[index].Attributes & SPEED_MASK;
			if (speed)
			{
				SIZE dx, dy;
				COUNT old_angle;

				dx = curLanderLoc.x - ElementPtr->next.location.x;
				if (dx < 0 && dx < -(SCALED_MAP_WIDTH << (MAG_SHIFT - 1)))
					dx += SCALED_MAP_WIDTH << MAG_SHIFT;
				else if (dx > (SCALED_MAP_WIDTH << (MAG_SHIFT - 1)))
					dx -= SCALED_MAP_WIDTH << MAG_SHIFT;
				dy = curLanderLoc.y - ElementPtr->next.location.y;
				angle = ARCTAN (dx, dy);
				if (dx < 0)
					dx = -dx;
				if (dy < 0)
					dy = -dy;

				if (dx >= MapSurface.width || dy >= MapSurface.width
						|| dx * dx + dy * dy
							>= MapSurface.width * MapSurface.width)
				{
					ElementPtr->mass_points &= ~CREATURE_AWARE;
				}
				else if (!(ElementPtr->mass_points & CREATURE_AWARE))
				{
					BYTE DetectPercent;

					DetectPercent = (((BYTE)(CreatureData[index].Attributes
							& AWARENESS_MASK) >> AWARENESS_SHIFT) + 1)
							* (30 / 6);
							// XXX: Shouldn't this be dependent on
							// PLANET_SIDE_RATE somehow? And why is it
							// written as '30 / 6' instead of 5? Does the
							// 30 specify the (PC) framerate? That doesn't
							// make sense; I would expect it to be in the
							// denominator. And even then, it wouldn't give
							// the same results with different frame rates,
							// as repeating 'random(x / 30)' 30 times
							// doesn't generally have the same result as
							// repeating 'random(x / 35)' 25 times. - SvdB
					if (TFB_Random () % 100 < DetectPercent)
					{
						ElementPtr->thrust_wait = 0;
						ElementPtr->mass_points |= CREATURE_AWARE;
					}
				}

				if (ElementPtr->next.location.y == 0
						|| ElementPtr->next.location.y ==
						(MAP_HEIGHT << MAG_SHIFT) - 1)
					ElementPtr->thrust_wait = 0;

				old_angle = GetVelocityTravelAngle (&ElementPtr->velocity);
				if (ElementPtr->thrust_wait)
				{
					--ElementPtr->thrust_wait;
					angle = old_angle;
				}
				else if (!(ElementPtr->mass_points & CREATURE_AWARE)
						|| (CreatureData[index].Attributes
						& BEHAVIOR_MASK) == BEHAVIOR_UNPREDICTABLE)
				{
					COUNT rand_val;

					rand_val = TFB_Random ();
					angle = NORMALIZE_ANGLE (LOBYTE (rand_val));
					ElementPtr->thrust_wait =
							(HIBYTE (rand_val) >> 2) + 10;
				}
				else if ((CreatureData[index].Attributes
						& BEHAVIOR_MASK) == BEHAVIOR_FLEE)
				{
					if (ElementPtr->next.location.y == 0
							|| ElementPtr->next.location.y ==
							(MAP_HEIGHT << MAG_SHIFT) - 1)
					{
						if (angle & (HALF_CIRCLE - 1))
							angle = HALF_CIRCLE - angle;
						else if (old_angle == QUADRANT
								|| old_angle == (FULL_CIRCLE - QUADRANT))
							angle = old_angle;
						else
							angle = ((TFB_Random () & 1)
										* HALF_CIRCLE) - QUADRANT;
						ElementPtr->thrust_wait = 5;
					}
					angle = NORMALIZE_ANGLE (angle + HALF_CIRCLE);
				}

				switch (speed)
				{
					case SPEED_SLOW:
						speed = WORLD_TO_VELOCITY (2 * 1) >> 2;
						break;
					case SPEED_MEDIUM:
						speed = WORLD_TO_VELOCITY (2 * 1) >> 1;
						break;
					case SPEED_FAST:
						speed = WORLD_TO_VELOCITY (2 * 1) * 9 / 10;
						break;
				}
				speed = RES_SCALE (speed);

				SetVelocityComponents (&ElementPtr->velocity,
						COSINE (angle, speed), SINE (angle, speed));
			}
		}
	}
}

static void
disaster_animation (ELEMENT *ElementPtr)
{
	COUNT frame_index, angle;
	PRIMITIVE *pPrim;

	pPrim = &DisplayArray[ElementPtr->PrimIndex];

	frame_index = GetFrameIndex (pPrim->Object.Stamp.frame) + 1;
	if (LONIBBLE (ElementPtr->turn_wait))
		--ElementPtr->turn_wait;
	else
	{
		ElementPtr->turn_wait += HINIBBLE (ElementPtr->turn_wait);

		switch (ElementPtr->mass_points)
		{
			case EARTHQUAKE_DISASTER:
			{
				SIZE s;

				pPrim->Object.Stamp.frame =
						IncFrameIndex (pPrim->Object.Stamp.frame);

				if (frame_index < 5)
					s = (14 - frame_index) >> 1;
				else if (frame_index >= 13)
					s = (22 - frame_index) >> 1;
				else
					s = 0;
				// XXX: Was 0x8000 the background flag on 3DO?
				//SetPrimColor (pPrim, BUILD_COLOR (0x8000 | MAKE_RGB15 (0x1F, 0x1F, 0x1F), s));
				if (is3DO (optHazardFade))
					SetPrimColor (pPrim, BUILD_COLOR_RGBA (0xFF, 0xFF, 0xFF, 0x1F * (s + 1)));
				else 
					SetPrimColor (pPrim, WHITE_COLOR);
				if (frame_index == 13)
					PlaySound (SetAbsSoundIndex (
							LanderSounds, EARTHQUAKE_DISASTER),
							NotPositional (), NULL, GAME_SOUND_PRIORITY);
			}
			break;

			case LAVASPOT_DISASTER:
				pPrim->Object.Stamp.frame =
					IncFrameIndex (pPrim->Object.Stamp.frame);
				if (frame_index == 5 && TFB_Random () % 100 < 90)
				{
					HELEMENT hLavaElement;

					/* Change lava-spot direction of travel */
					hLavaElement = AllocElement ();
					if (hLavaElement)
					{
						ELEMENT *LavaElementPtr;
						PRIMITIVE *LavaPrim;

						angle = FACING_TO_ANGLE (ElementPtr->facing);

						LockElement (hLavaElement, &LavaElementPtr);

						LavaPrim = &DisplayArray[LavaElementPtr->PrimIndex];
						LavaElementPtr->playerNr = PS_NON_PLAYER;
						LavaElementPtr->state_flags = FINITE_LIFE;
						LavaElementPtr->preprocess_func = disaster_animation;
						LavaElementPtr->mass_points = LAVASPOT_DISASTER;
						
						LavaElementPtr->next.location =
								ElementPtr->next.location;
						LavaElementPtr->next.location.x +=
								COSINE (angle, RES_SCALE (4));
						LavaElementPtr->next.location.y +=
								SINE (angle, RES_SCALE (4));

						if (LavaElementPtr->next.location.y < 0)
							LavaElementPtr->next.location.y = 0;
						else if (LavaElementPtr->next.location.y >=
								(MAP_HEIGHT << MAG_SHIFT))
							LavaElementPtr->next.location.y =
									(MAP_HEIGHT << MAG_SHIFT) - 1;

						if (LavaElementPtr->next.location.x < 0)
							LavaElementPtr->next.location.x +=
									SCALED_MAP_WIDTH << MAG_SHIFT;
						else
							LavaElementPtr->next.location.x %=
									SCALED_MAP_WIDTH << MAG_SHIFT;

						SetPrimType (LavaPrim, STAMP_PRIM);
						LavaElementPtr->facing = NORMALIZE_FACING (
								ElementPtr->facing + (TFB_Random () % 3 - 1));
						LavaPrim->Object.Stamp.frame = 
								LanderFrame[LAVASPOT_DISASTER];
						LavaElementPtr->turn_wait = MAKE_BYTE (0, 0);

						LavaElementPtr->life_span =
							GetFrameCount(LavaPrim->Object.Stamp.frame)
							* (LONIBBLE (LavaElementPtr->turn_wait) + 1) - 1;

						UnlockElement (hLavaElement);
						PutElement (hLavaElement);
					}
				}
			break;

			case SAFE_LIGHTNING:
			case LIGHTNING_DISASTER:
			{
				COUNT num_frames;

				num_frames = GetFrameCount (pPrim->Object.Stamp.frame) - 7;
				if (GetFrameIndex (pPrim->Object.Stamp.frame) >= num_frames)
				{
					/* Advance to the next surface strike effect frame */
					// XXX: This is unused, we never get here
					pPrim->Object.Stamp.frame =
							IncFrameIndex (pPrim->Object.Stamp.frame);
				}
				else
				{
					Color c;

					if (is3DO (optHazardFade))
					{
						SIZE s;

						s = 7 - ((SIZE)ElementPtr->cycle -
								(SIZE)ElementPtr->life_span);
						if (s < 0)
							s = 0;

						c = BUILD_COLOR_RGBA (0xFF, 0xFF, 0xFF, 0x1F * (s + 1));
					}
					else if (isPC (optHazardFade))
					{
						c = GetColorMapColor (0x01, 0xF +
							(((SIZE)ElementPtr->cycle -
								(SIZE)ElementPtr->life_span) >> 1));
					}
					else
						c = WHITE_COLOR;

					SetPrimColor (pPrim, c);

					if (ElementPtr->mass_points == LIGHTNING_DISASTER)
					{
						/* This one always strikes the lander and can hurt */
						if (pPSD->crew_left && TFB_Random () % 100 < 10
								&& !pPSD->InTransit)
							lander_flags |= KILL_CREW;

						ElementPtr->next.location = curLanderLoc;
					}

					pPrim->Object.Stamp.frame =
							SetAbsFrameIndex (pPrim->Object.Stamp.frame,
							TFB_Random () % num_frames);
				}

				ElementPtr->turn_wait += HINIBBLE (ElementPtr->turn_wait);

				if (GetSuccLink (DisplayLinks) != ElementPtr->PrimIndex)
					lander_flags |= ADD_AT_END;
			}			
			break;
		default:
			break;
		}
	}
}

static void
lander_explosion_animation (ELEMENT *ElementPtr)
{
	PRIMITIVE *pPrim;

	pPrim = &DisplayArray[ElementPtr->PrimIndex];

	if (LONIBBLE (ElementPtr->turn_wait))
		--ElementPtr->turn_wait;
	else
	{// Lander explosion
		ElementPtr->turn_wait += HINIBBLE (ElementPtr->turn_wait);

		pPrim->Object.Stamp.frame =
				IncFrameIndex (pPrim->Object.Stamp.frame);
	}

	lander_flags |= ADD_AT_END;
}

#define NUM_LANDER_CREW 12

static void
DrawCrewmanIcon (BYTE state, BYTE pos)
{
	STAMP s;
	CONTEXT OldContext;

	s.frame = SetAbsFrameIndex (LanderFrame[0], 44 + state);

	OldContext = SetContext (LanderContext);

	s.origin.x = landerUIPoints[1].x + (RES_SCALE (6)
		* (pos % num_crew_cols));
	s.origin.y = landerUIPoints[1].y - (RES_SCALE (6)
		* (pos / num_crew_cols));

	DrawStamp (&s);
	SetContext (OldContext);
}

static void
DeltaLanderCrew (SIZE crew_delta, COUNT which_disaster)
{
	BYTE state = LANDERSEAT_ALIVE;

	if (crew_delta > 0)
	{// Filling up the crew bar when landing.
		crew_delta = pPSD->crew_left;
		pPSD->crew_left += 1;
	}
	else
	{
		pPSD->shield_hit = 0;

		if (pPSD->crew_left < 1)
			return; // irrelevant -- all dead

		if (GET_GAME_STATE (LANDER_SHIELDS) & (1 << which_disaster) &&
				(TFB_Random () % 100 < 95) || optGodModes >= OPTVAL_INF_HEALTH)
		{	// Shield absorbed damage or immortal
			pPSD->shield_hit = MAKE_BYTE (DAMAGE_CYCLE,
					(EXTENDED ? which_disaster : 0));
			return;
		}
		else
		{	// No shield, or rolled 5% fail chance
			pPSD->damage_index = DAMAGE_CYCLE;
			--pPSD->crew_left;
			crew_delta = pPSD->crew_left;

			state = LANDERSEAT_DEAD;

			PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_INJURED),
					NotPositional (), NULL, GAME_SOUND_PRIORITY);

			if (optLanderView == 3)
			{
				pPSD->FullscreenUI.CrewTimeOut = NUM_CREW_FRAMES;
				return;
			}
		}
	}
	
	DrawCrewmanIcon (state, (BYTE)crew_delta);
}

#define WS_BASELINE_X ((SCREEN_WIDTH >> 1) - (RES_SCALE (4) * (num_crew_cols - 1) / 2))
#define WS_BASELINE_Y ((SCREEN_HEIGHT >> 1) + RES_SCALE (8) + RES_SCALE (2))

static void
FullScreenLanderCrew (void)
{
	int i;
	RECT r;

	if (pPSD->crew_left == 0)
	{
		pPSD->FullscreenUI.CrewTimeOut = 0;
		return;
	}

	if (pPSD->FullscreenUI.CrewTimeOut == 0)
		return;

	r.corner = MAKE_POINT (0, 0);
	r.extent.width = RES_SCALE (3);
	r.extent.height = RES_SCALE (3);

	for (i = 0; i < pPSD->crew_left; ++i)
	{
		r.corner.x = WS_BASELINE_X + (RES_SCALE (4) * (i % num_crew_cols));
		r.corner.y = WS_BASELINE_Y + (RES_SCALE (4) * (i / num_crew_cols));
		DrawStarConBox (&r, RES_SCALE (1), BLACK_COLOR, BLACK_COLOR,
				TRUE, BRIGHT_GREEN_COLOR, FALSE, NULL_COLOR);
	}

	pPSD->FullscreenUI.CrewTimeOut--;
}

#define CREW_SHIFT (RES_SCALE (8) - (pPSD->crew_left < 7 ? RES_SCALE (4) : 0))
#define ELEMENT_SHIFT (pPSD->ElementLevel == 0 ? RES_SCALE (4) : 0)

static void
FullScreenCargo (void)
{
	RECT r;
	Color old_color;
	float element_percent = 0.0f;

	if (!pPSD->crew_left || !pPSD->FullscreenUI.CargoTimeOut)
	{
		pPSD->FullscreenUI.CargoTimeOut = 0;
		return;
	}

	old_color = SetContextForeGroundColor (BRIGHT_RED_COLOR);

	// Minerals Bar
	if (pPSD->ElementLevel > 0)
	{
		r.corner = MAKE_POINT (WS_BASELINE_X, WS_BASELINE_Y);
		if (pPSD->FullscreenUI.CrewTimeOut)
			r.corner.y = WS_BASELINE_Y + CREW_SHIFT;

		r.extent.width = RES_SCALE (23);
		r.extent.height = RES_SCALE (3);

		DrawStarConBox (&r, RES_SCALE (1), BLACK_COLOR, BLACK_COLOR,
			TRUE, BUILD_COLOR_RGB (64, 0, 0), FALSE, NULL_COLOR);

		r.corner.x = WS_BASELINE_X + RES_SCALE (1);
		r.corner.y = WS_BASELINE_Y + RES_SCALE (1);
		r.extent.height = RES_SCALE (1);

		if (pPSD->FullscreenUI.CrewTimeOut)
			r.corner.y = WS_BASELINE_Y + RES_SCALE (1) + CREW_SHIFT;

		element_percent =
					(float)pPSD->ElementLevel / (float)pPSD->MaxElementLevel;
		if (element_percent > 0.04f)
		{
			r.extent.width = RES_SCALE (21) * element_percent;
			DrawFilledRectangle (&r);
		}
	}

	// Biologicals Bar
	if (pPSD->BiologicalLevel > 0)
	{
		r.corner = MAKE_POINT (WS_BASELINE_X, WS_BASELINE_Y +
				RES_SCALE (4) - ELEMENT_SHIFT);

		if (pPSD->FullscreenUI.CrewTimeOut)
		{
			r.corner.y = WS_BASELINE_Y + RES_SCALE (4) +
					CREW_SHIFT - ELEMENT_SHIFT;
		}

		r.extent.width = RES_SCALE (23);
		r.extent.height = RES_SCALE (3);

		DrawStarConBox (&r, RES_SCALE (1), BLACK_COLOR, BLACK_COLOR,
			TRUE, BUILD_COLOR_RGB (0, 0, 64), FALSE, NULL_COLOR);


		r.corner.x = WS_BASELINE_X + RES_SCALE (1);
		r.corner.y = WS_BASELINE_Y + RES_SCALE (5) - ELEMENT_SHIFT;
		r.extent.height = RES_SCALE (1);

		if (pPSD->FullscreenUI.CrewTimeOut)
		{
			r.corner.y = WS_BASELINE_Y + RES_SCALE (5) +
					CREW_SHIFT - ELEMENT_SHIFT;
		}

		SetContextForeGroundColor (BRIGHT_BLUE_COLOR);

		element_percent = (float)pPSD->BiologicalLevel / (float)MAX_SCROUNGED;
		if (element_percent > 0.04f)
		{
			r.extent.width = RES_SCALE (21) * element_percent;
			DrawFilledRectangle (&r);
		}
	}

	SetContextForeGroundColor (old_color);

	pPSD->FullscreenUI.CargoTimeOut--;
}

static void
FillLanderHold (COUNT scan, COUNT NumRetrieved)
{
	COUNT start_count, tmpholdint, minFrameIdx, bioFrameIdx;
	STAMP s;
	CONTEXT OldContext;

	PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_PICKUP),
			NotPositional (), NULL, GAME_SOUND_PRIORITY);

	pPSD->FullscreenUI.CargoTimeOut = NUM_CREW_FRAMES;

	minFrameIdx = 51 + (!optLanderView ? 4 : 0);
	bioFrameIdx = 53 + (!optLanderView ? 4 : 0);

	if (scan == BIOLOGICAL_SCAN)
	{
		start_count = pPSD->BiologicalLevel;

		s.frame = SetAbsFrameIndex (LanderFrame[0], bioFrameIdx);

		pPSD->BiologicalLevel += NumRetrieved;
	}
	else
	{
		start_count = pPSD->ElementLevel;
		pPSD->ElementLevel += NumRetrieved;
		if (GET_GAME_STATE (IMPROVED_LANDER_CARGO))
		{
			start_count >>= 1;
			NumRetrieved = (pPSD->ElementLevel >> 1) - start_count;
		}

		s.frame = SetAbsFrameIndex (LanderFrame[0], minFrameIdx);
	}

	if (optLanderView < 3)
	{
		tmpholdint =
				((start_count + NumRetrieved) * MAX_HOLD_BARS / MAX_SCROUNGED)
				- ((start_count * MAX_HOLD_BARS / MAX_SCROUNGED)
				+ (NumRetrieved * MAX_HOLD_BARS / MAX_SCROUNGED));
		start_count = start_count * MAX_HOLD_BARS / MAX_SCROUNGED;
		NumRetrieved = (NumRetrieved * MAX_HOLD_BARS / MAX_SCROUNGED)
				+ tmpholdint;

		s.origin.x = 0;
		s.origin.y = -(int)RES_SCALE (start_count);
		if (!(start_count & 1))
			s.frame = IncFrameIndex (s.frame);

		OldContext = SetContext (LanderContext);

		while (NumRetrieved--)
		{
			if (start_count++ & 1)
				s.frame = IncFrameIndex (s.frame);
			else
				s.frame = DecFrameIndex (s.frame);

			DrawStamp (&s);

			s.origin.y -= RES_SCALE (1);
		}
		SetContext (OldContext);
	}
}

static void
SetupPickupText (ELEMENT *elemPtr, COUNT textIndex, BYTE NumRetrieved,
		BYTE NumLeft, BYTE textColor, BOOLEAN tieToElem)
{
	UNICODE *pStr1;
	UNICODE *pStr2;
	POPUP_TEXT *popup;

	if (pPSD->CurrElement != elemPtr)
	{
		pPSD->PopupCount = optLanderView
			? (++pPSD->PopupCount) % 3
			: pPSD->PopupCount;

		pPSD->CurrElement = elemPtr;
	}
	
	popup = &pPSD->MineralText[pPSD->PopupCount];
	popup->ElemPtr = tieToElem ? elemPtr : NULL;

	if (LOBYTE (popup->NumFrames))
		return;

	if (!optEnhancedMsgs)
		textColor = RADIOACTIVE;

	if (NumLeft != 255 && optEnhancedMsgs)
		sprintf (popup->AmountBuf, "%u/%u", NumRetrieved, NumLeft);
	else
		sprintf (popup->AmountBuf, "%u", NumRetrieved);
	
	popup->NumFrames = NUM_TEXT_FRAMES | (textColor << 8);

	popup->Text[0].baseline = optLanderView
			? DisplayArray[elemPtr->PrimIndex].Object.Stamp.origin
			: MAKE_POINT (RADAR_WIDTH >> 1, RES_SCALE (8));			
	popup->Text[0].CharCount = (COUNT)utf8StringCount (popup->AmountBuf);

	pStr1 = GAME_STRING (textIndex);
	pStr2 = strchr (pStr1, ' ');

	popup->Text[1].pStr = pStr1;
	popup->Text[1].CharCount = pStr2
			? (COUNT)utf8StringCountN (pStr1, pStr2)
			: (COUNT)utf8StringCount (pStr1);
	popup->Text[1].baseline = popup->Text[0].baseline;
	popup->Text[1].baseline.y += RES_SCALE (7);

	popup->Text[2].pStr = pStr2 ? ++pStr2 : "";
	popup->Text[2].CharCount = pStr2
			? (COUNT)utf8StringCount(pStr2)
			: 0;
	popup->Text[2].baseline = popup->Text[1].baseline;
	popup->Text[2].baseline.y += RES_SCALE (7);
}

// returns true if the node was picked up.
static bool
pickupMineralNode (COUNT NumRetrieved, ELEMENT *ElementPtr)
{
	BYTE EType;
	BOOLEAN pickedUp = TRUE;
	BYTE NodeLeft = 255;

	if (pPSD->ElementLevel >= pPSD->MaxElementLevel)
	{
		// Lander full
		PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_FULL),
				NotPositional (), NULL, GAME_SOUND_PRIORITY);

		if (optEnhancedMsgs)
			SetupPickupText (ElementPtr, ELEMENTS_STRING_BASE + 133,
					0, ElementPtr->mass_points, RADIOACTIVE, TRUE);
		return false;
	}

	if (pPSD->ElementLevel + NumRetrieved > pPSD->MaxElementLevel)
	{
		// Deposit could only be picked up partially.
		NumRetrieved = (COUNT)(pPSD->MaxElementLevel - pPSD->ElementLevel);

		NodeLeft = ElementPtr->mass_points;

		if (optPartialPickup)
		{
			BYTE oldMass = ElementPtr->mass_points;
			BYTE newMass = ElementPtr->mass_points - NumRetrieved;
			BYTE gfxOffs;

			pSolarSysState->SysInfo.PlanetInfo.
				PartiallyScavengedList[MINERAL_SCAN]
				[HIBYTE(ElementPtr->scan_node) - 1] = NumRetrieved;

			gfxOffs = (oldMass > 22 && newMass <= 22) +
				(oldMass > 15 && newMass <= 15);

			ElementPtr->mass_points = newMass;

			ElementPtr->next.image.frame -= gfxOffs;

			ElementPtr->state_flags |= CHANGING;
			SET_GAME_STATE (PLANETARY_CHANGE, 1);

			DisplayArray[ElementPtr->PrimIndex].Object.Stamp.frame -= gfxOffs;

			pickedUp = FALSE;
		}
	}

	FillLanderHold (MINERAL_SCAN, NumRetrieved);

	if (optScatterElements)
	{
		BYTE NumNodesGrabbed = pPSD->NodeData.NumNodesGrabbed;

		pPSD->NodeData.NodeType[NumNodesGrabbed] = ElementPtr->turn_wait;
		pPSD->NodeData.NodeAmounts[NumNodesGrabbed] = NumRetrieved;
		pPSD->NodeData.NumNodesGrabbed++;
	}

	EType = ElementPtr->turn_wait;
	pPSD->ElementAmounts[ElementCategory (EType)] += NumRetrieved;

	SetupPickupText (ElementPtr, EType + ELEMENTS_STRING_BASE,
			NumRetrieved, NodeLeft, ElementCategory (EType), !pickedUp);

	return pickedUp;
}

static bool
pickupBioNode (COUNT NumRetrieved, ELEMENT *ElementPtr)
{
	if (pPSD->BiologicalLevel >= MAX_SCROUNGED || (optPartialPickup &&
			(pPSD->BiologicalLevel + NumRetrieved > MAX_SCROUNGED)))
	{
		// Lander is full.
		PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_FULL),
				NotPositional (), NULL, GAME_SOUND_PRIORITY);
		if (optEnhancedMsgs)
			SetupPickupText (ElementPtr, ELEMENTS_STRING_BASE + 134,
					0, ElementPtr->mass_points, RADIOACTIVE, TRUE);
		return false;
	}

	if (pPSD->BiologicalLevel + NumRetrieved > MAX_SCROUNGED)
	{
		// Node could only be picked up partially.
		NumRetrieved = (COUNT)(MAX_SCROUNGED - pPSD->BiologicalLevel);
	}

	FillLanderHold (BIOLOGICAL_SCAN, NumRetrieved);

	if (optEnhancedMsgs)
		SetupPickupText (ElementPtr, ElementPtr->thrust_wait 
				+ BIOLOGICAL_STRING_BASE, NumRetrieved, 255, NOBLE, FALSE);

	return true;
}

static void
shotCreature (ELEMENT *ElementPtr, BYTE value,
		INTERSECT_CONTROL *LanderControl, PRIMITIVE *pPrim)
{
	if (ElementPtr->hit_points == 0)
	{
		// Creature is already canned.
		return;
	}

	--ElementPtr->hit_points;
	if (ElementPtr->hit_points == 0)
	{
		// Can other creatures.
		// Stash the type of creature in the
		// thrust_wait field.  It seems to be unused
		// by the game for anything at this point
		ElementPtr->thrust_wait =
				ElementPtr->mass_points & ~CREATURE_AWARE;
		ElementPtr->mass_points = value;
		DisplayArray[ElementPtr->PrimIndex].Object.Stamp.frame =
				pSolarSysState->PlanetSideFrame[0];
	}
	else if (CreatureData[ElementPtr->mass_points & ~CREATURE_AWARE]
			.Attributes & SPEED_MASK)
	{
		COUNT angle;

		angle = FACING_TO_ANGLE (GetFrameIndex (
				LanderControl->IntersectStamp.frame) -
				ANGLE_TO_FACING (FULL_CIRCLE));
		DeltaVelocityComponents (&ElementPtr->velocity,
				COSINE (angle, WORLD_TO_VELOCITY (RES_SCALE (1))),
				SINE (angle, WORLD_TO_VELOCITY (RES_SCALE (1))));
		ElementPtr->thrust_wait = 0;
		ElementPtr->mass_points |= CREATURE_AWARE;
	}

	if ((ElementPtr->mass_points & ~CREATURE_AWARE) == BRAINBOX_BULLDOZER)
	{
		// Bulldozers on the moon explode
		// Only in EXTENDED
		// Cannot reach this IF statement otherwise - bulldozers filter 
		// out on collision check because of their val being 0
		ElementPtr->state_flags = FINITE_LIFE;
		ElementPtr->life_span = 6 + EXPLOSION_LIFE * 3 - 1;
	}

	SetPrimType (pPrim, STAMPFILL_PRIM);
	ElementPtr->colorCycleIndex = NUM_DAMAGE_COLORS - 1;

	PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_HITS),
			NotPositional (), NULL, GAME_SOUND_PRIORITY);
}

static void
DrawRadarArea (void)
{
	DrawRadarBorder ();
	DrawMineralHelpers ();
}

static void
CheckObjectCollision (COUNT index)
{
	INTERSECT_CONTROL LanderControl;
	DRAWABLE LanderHandle;
	PRIMITIVE *pPrim;
	PRIMITIVE *pLanderPrim;

	if (index != END_OF_LIST)
	{
		pLanderPrim = &DisplayArray[index];
		LanderControl.IntersectStamp = pLanderPrim->Object.Stamp;
		index = GetPredLink (GetPrimLinks (pLanderPrim));
	}
	else
	{
		pLanderPrim = 0;
		LanderControl.IntersectStamp.origin.x = MapSurface.width >> 1;
		LanderControl.IntersectStamp.origin.y = MapSurface.height >> 1;
		LanderControl.IntersectStamp.frame = LanderFrame[0];
		index = GetSuccLink (DisplayLinks);
	}

	LanderControl.EndPoint = LanderControl.IntersectStamp.origin;
	LanderHandle =
			GetFrameParentDrawable (LanderControl.IntersectStamp.frame);

	for (; index != END_OF_LIST; index = GetPredLink (GetPrimLinks (pPrim)))
	{
		INTERSECT_CONTROL ElementControl;
		HELEMENT hElement, hNextElement;

		pPrim = &DisplayArray[index];
		ElementControl.IntersectStamp = pPrim->Object.Stamp;
		ElementControl.EndPoint = ElementControl.IntersectStamp.origin;

		if (GetFrameParentDrawable (ElementControl.IntersectStamp.frame)
				== LanderHandle)
		{
			CheckObjectCollision (index);
			continue;
		}

		if (!DrawablesIntersect (&LanderControl,
				&ElementControl, MAX_TIME_VALUE))
			continue;

		for (hElement = GetHeadElement (); hElement;
				hElement = hNextElement)
		{
			ELEMENT *ElementPtr;

			LockElement (hElement, &ElementPtr);
			hNextElement = GetSuccElement (ElementPtr);

			if (&DisplayArray[ElementPtr->PrimIndex] == pLanderPrim)
			{
				ElementPtr->state_flags |= DISAPPEARING;
				UnlockElement (hElement);
				continue;
			}
			
			if (&DisplayArray[ElementPtr->PrimIndex] != pPrim
					|| ElementPtr->playerNr != PS_NON_PLAYER)
			{
				UnlockElement (hElement);
				continue;
			}

			{
				COUNT scan, NumRetrieved;
				SIZE which_node;

				scan = LOBYTE (ElementPtr->scan_node);
				if (pLanderPrim == 0)
				{
					/* Collision of lander with another object */
					if (pPSD->crew_left == 0 || pPSD->InTransit)
						break;

					if (ElementPtr->state_flags & FINITE_LIFE)
					{
						/* A natural disaster */
						scan = ElementPtr->mass_points;
						switch (scan)
						{
							case EARTHQUAKE_DISASTER:
							case LAVASPOT_DISASTER:
								if (TFB_Random () % 100 < 25)
									DeltaLanderCrew (-1, scan);
								break;
						}

						UnlockElement (hElement);
						continue;
					}
					else if (scan == ENERGY_SCAN)
					{
						KillAutopilot ();

						// noop; handled by generation funcs, see below
						if (optLanderView < 3)
							DrawRadarArea ();
					}
					else if (scan == BIOLOGICAL_SCAN
							&& ElementPtr->hit_points)
					{
						BYTE danger_vals[] =
						{
							0, 6, 13, 26
						};
						int creatureIndex = ElementPtr->mass_points
								& ~CREATURE_AWARE;
						int dangerLevel =
								(CreatureData[creatureIndex].Attributes &
								DANGER_MASK) >> DANGER_SHIFT;

						if (TFB_Random () % 128 < danger_vals[dangerLevel])
						{
							PlaySound (SetAbsSoundIndex (
									LanderSounds, BIOLOGICAL_DISASTER),
									NotPositional (), NULL,
									GAME_SOUND_PRIORITY);
							DeltaLanderCrew (-1, BIOLOGICAL_DISASTER);
						}
						UnlockElement (hElement);
						continue;
					}

					NumRetrieved = ElementPtr->mass_points;
				}
				else if (ElementPtr->state_flags & FINITE_LIFE)
				{
					/* Collision of a stun bolt with a natural disaster */
					UnlockElement (hElement);
					continue;
				}
				else
				{
					BYTE value;

					if (scan == ENERGY_SCAN)
					{
						/* Collision of a stun bolt with an energy node */
						UnlockElement (hElement);
						break;
					}

					if (scan == BIOLOGICAL_SCAN
							&& (value = LONIBBLE (CreatureData[
							ElementPtr->mass_points
							& ~CREATURE_AWARE
							].ValueAndHitPoints)))
					{
						// Collision of a stun bolt with a viable creature
						shotCreature (ElementPtr, value, &LanderControl,
								pPrim);
						UnlockElement (hElement);
						break;
					}

					NumRetrieved = 0;
				}

				if (NumRetrieved)
				{
					switch (scan)
					{
						case ENERGY_SCAN:
							break;
						case MINERAL_SCAN:
							if (!pickupMineralNode (NumRetrieved, ElementPtr))
								continue;
							break;
						case BIOLOGICAL_SCAN:
							if (!pickupBioNode (NumRetrieved, ElementPtr))
								continue;
							break;
					}
				}

				which_node = HIBYTE (ElementPtr->scan_node) - 1;
				if (callPickupForScanType (pSolarSysState,
						pSolarSysState->pOrbitalDesc, which_node, scan))
				{	// Node retrieved, remove from the surface
					setNodeRetrieved (&pSolarSysState->SysInfo.PlanetInfo,
							scan, which_node);
					SET_GAME_STATE (PLANETARY_CHANGE, 1);
					ElementPtr->state_flags |= DISAPPEARING;
				}
				UnlockElement (hElement);
			}
		}
	}
}

static void
AddDisaster (COUNT which_disaster)
{
	HELEMENT hDisasterElement;

	hDisasterElement = AllocElement ();
	if (hDisasterElement)
	{
		DWORD rand_val;
		ELEMENT *DisasterElementPtr;
		PRIMITIVE *pPrim;
		COORD x_offs, y_offs;

		LockElement (hDisasterElement, &DisasterElementPtr);

		pPrim = &DisplayArray[DisasterElementPtr->PrimIndex];
		DisasterElementPtr->playerNr = PS_NON_PLAYER;
		DisasterElementPtr->state_flags = FINITE_LIFE;
		DisasterElementPtr->preprocess_func = disaster_animation;

		if (which_disaster == LIGHTNING_DISASTER)
			which_disaster = (TFB_Random () % 100 >= 25 ? 
				SAFE_LIGHTNING : LIGHTNING_DISASTER);

		DisasterElementPtr->mass_points = which_disaster;

		rand_val = TFB_Random ();

		if (which_disaster == EARTHQUAKE_DISASTER)
		{
			x_offs = ((UNSCALED_MAP_WIDTH << MAG_SHIFT)
				- (UNSCALED_SURFACE_WIDTH * 3 / 8))
				+ (LOWORD (rand_val) % (UNSCALED_SURFACE_WIDTH * 3 / 4));
			y_offs = ((SC2_MAP_HEIGHT << MAG_SHIFT)
				- (UNSCALED_SURFACE_HEIGHT * 3 / 8))
				+ (HIWORD (rand_val) % (UNSCALED_SURFACE_HEIGHT * 3 / 4));

			DisasterElementPtr->next.location.x = (curLanderLoc.x
					+ RES_SCALE (x_offs))
					% (SCALED_MAP_WIDTH << MAG_SHIFT);
			DisasterElementPtr->next.location.y = (curLanderLoc.y
					+ RES_SCALE (y_offs))
					% (MAP_HEIGHT << MAG_SHIFT);

			if (isPC (optHazardFade))
				SetPrimType (pPrim, STAMP_PRIM);
			else
				SetPrimType (pPrim, STAMPFILL_PRIM);

			pPrim->Object.Stamp.frame = LanderFrame[EARTHQUAKE_DISASTER];
			DisasterElementPtr->turn_wait = MAKE_BYTE (2, 2);

			DisasterElementPtr->life_span =
				GetFrameCount (pPrim->Object.Stamp.frame)
				* (LONIBBLE (DisasterElementPtr->turn_wait) + 1) - 1;
		}
		else if (which_disaster == LAVASPOT_DISASTER)
		{
			x_offs = ((UNSCALED_MAP_WIDTH << MAG_SHIFT)
				- (UNSCALED_SURFACE_WIDTH * 3 / 8))
				+ (LOWORD (rand_val) % (UNSCALED_SURFACE_WIDTH * 3 / 4));
			y_offs = ((SC2_MAP_HEIGHT << MAG_SHIFT)
				- (UNSCALED_SURFACE_HEIGHT * 3 / 8))
				+ (HIWORD (rand_val) % (UNSCALED_SURFACE_HEIGHT * 3 / 4));

			DisasterElementPtr->next.location.x = (curLanderLoc.x
					+ RES_SCALE (x_offs))
					% (SCALED_MAP_WIDTH << MAG_SHIFT);
			DisasterElementPtr->next.location.y = (curLanderLoc.y
					+ RES_SCALE (y_offs))
					% (MAP_HEIGHT << MAG_SHIFT);

			SetPrimType (pPrim, STAMP_PRIM);
			DisasterElementPtr->facing =
					NORMALIZE_FACING (TFB_Random ());
			pPrim->Object.Stamp.frame = LanderFrame[LAVASPOT_DISASTER];
			DisasterElementPtr->turn_wait = MAKE_BYTE (0, 0);

			DisasterElementPtr->life_span =
				GetFrameCount (pPrim->Object.Stamp.frame)
				* (LONIBBLE (DisasterElementPtr->turn_wait) + 1) - 1;

			PlaySound (SetAbsSoundIndex (LanderSounds, LAVASPOT_DISASTER),
				NotPositional (), NULL, GAME_SOUND_PRIORITY);
		}
		else
		{
			x_offs = ((UNSCALED_MAP_WIDTH << MAG_SHIFT) 
				- ((UNSCALED_SURFACE_WIDTH >> 1) - 6))
				+ (LOBYTE (rand_val) % (UNSCALED_SURFACE_WIDTH - 12));

			y_offs = ((SC2_MAP_HEIGHT << MAG_SHIFT)
				- ((UNSCALED_SURFACE_HEIGHT >> 1) - 6))
				+ (HIBYTE (rand_val) % (UNSCALED_SURFACE_HEIGHT - 12));

			DisasterElementPtr->next.location.x = (curLanderLoc.x
					+ RES_SCALE (x_offs))
					% (SCALED_MAP_WIDTH << MAG_SHIFT);
			DisasterElementPtr->next.location.y = (curLanderLoc.y
					+ RES_SCALE (y_offs))
					% (MAP_HEIGHT << MAG_SHIFT);

			SetPrimType (pPrim, STAMPFILL_PRIM);

			pPrim->Object.Stamp.frame = LanderFrame[LIGHTNING_DISASTER];

			DisasterElementPtr->life_span = 10 + (HIWORD (rand_val) % 10) + 1;
			DisasterElementPtr->cycle = DisasterElementPtr->life_span;

			PlaySound (SetAbsSoundIndex (LanderSounds, LIGHTNING_DISASTER),
				NotPositional (), NULL, GAME_SOUND_PRIORITY);
		}

		UnlockElement (hDisasterElement);

		PutElement (hDisasterElement);
	}
}

// This function replaces the ELEMENT manipulations typically
// done by PreProcess() and PostProcess() in process.c.Lander code does not
// call RedrawQueue()& Coand thus does not reap the benefits(or curses,
// depending how you look at it) of automatic flags processing.
static void
BuildObjectList (void)
{
	DWORD rand_val;
	POINT org;
	HELEMENT hElement, hNextElement;

	DisplayLinks = MakeLinks (END_OF_LIST, END_OF_LIST);
	
	lander_flags &= ~KILL_CREW;

	rand_val = TFB_Random ();

	if (LOBYTE (HIWORD (rand_val)) < pPSD->FireChance)
		AddDisaster (LAVASPOT_DISASTER);

	if (HIBYTE (LOWORD (rand_val)) < pPSD->TectonicsChance)
		AddDisaster (EARTHQUAKE_DISASTER);

	if (LOBYTE (LOWORD (rand_val)) < pPSD->WeatherChance)
		AddDisaster (LIGHTNING_DISASTER);

	org = curLanderLoc;
	for (hElement = GetHeadElement ();
			hElement; hElement = hNextElement)
	{
		SIZE dx, dy;
		ELEMENT *ElementPtr;

		LockElement (hElement, &ElementPtr);

		if (ElementPtr->life_span == 0
				|| (ElementPtr->state_flags & DISAPPEARING))
		{
			hNextElement = GetSuccElement (ElementPtr);
			UnlockElement (hElement);
			RemoveElement (hElement);
			FreeElement (hElement);
			continue;
		}
		else if (ElementPtr->state_flags & FINITE_LIFE)
			--ElementPtr->life_span;

		lander_flags &= ~ADD_AT_END;

		if (ElementPtr->preprocess_func)
			(*ElementPtr->preprocess_func) (ElementPtr);

		GetNextVelocityComponents (&ElementPtr->velocity, &dx, &dy, 1);
		if (dx || dy)
		{
			ElementPtr->next.location.x += dx;
			ElementPtr->next.location.y += dy;
				/* if not lander's shot */
			if (ElementPtr->playerNr != PS_HUMAN_PLAYER)
			{
				if (ElementPtr->next.location.y < 0)
					ElementPtr->next.location.y = 0;
				else if (ElementPtr->next.location.y
						>= (MAP_HEIGHT << MAG_SHIFT))
					ElementPtr->next.location.y =
							(MAP_HEIGHT << MAG_SHIFT) - 1;
			}
			if (ElementPtr->next.location.x < 0)
				ElementPtr->next.location.x +=
						SCALED_MAP_WIDTH << MAG_SHIFT;
			else
				ElementPtr->next.location.x %=
						SCALED_MAP_WIDTH << MAG_SHIFT;
			
			// XXX: APPEARING flag is set by scan.c for scanned blips
			if (ElementPtr->state_flags & APPEARING)
			{	// Update the location of a moving object on the scan map
				ElementPtr->current.location.x =
						ElementPtr->next.location.x >> MAG_SHIFT;
				ElementPtr->current.location.y =
						ElementPtr->next.location.y >> MAG_SHIFT;
			}
		}

		{
			PRIMITIVE *pPrim;

			pPrim = &DisplayArray[ElementPtr->PrimIndex];
			pPrim->Object.Stamp.origin.x =
					ElementPtr->next.location.x
					- org.x + (MapSurface.width >> 1);
			if (pPrim->Object.Stamp.origin.x >=
					(SCALED_MAP_WIDTH << MAG_SHIFT)
					- (MapSurface.width * 3 / 2))
				pPrim->Object.Stamp.origin.x -=
						SCALED_MAP_WIDTH << MAG_SHIFT;
			else if (pPrim->Object.Stamp.origin.x <=
					-((SCALED_MAP_WIDTH << MAG_SHIFT)
						- (MapSurface.width * 3 / 2)))
				pPrim->Object.Stamp.origin.x +=
						SCALED_MAP_WIDTH << MAG_SHIFT;

			pPrim->Object.Stamp.origin.y =
					ElementPtr->next.location.y
					- org.y + (MapSurface.height >> 1);

			if (lander_flags & ADD_AT_END)
				InsertPrim (&DisplayLinks, ElementPtr->PrimIndex,
						END_OF_LIST);				
			else
				InsertPrim (&DisplayLinks, ElementPtr->PrimIndex,
						GetPredLink (DisplayLinks));
		}

		hNextElement = GetSuccElement (ElementPtr);
		UnlockElement (hElement);
	}
}

static void
ScrollPlanetSide (SIZE dx, SIZE dy, int landingOffset)
{
	POINT new_pt;
	STAMP lander_s, shadow_s, shield_s;
	CONTEXT OldContext;

	new_pt.y = curLanderLoc.y + dy;
	if (new_pt.y < 0)
	{
		new_pt.y = 0;
		dy = new_pt.y - curLanderLoc.y;
		dx = 0;
		ZeroVelocityComponents (&GLOBAL (velocity));
	}
	else if (new_pt.y > (MAP_HEIGHT << MAG_SHIFT) - 1)
	{
		new_pt.y = (MAP_HEIGHT << MAG_SHIFT) - 1;
		dy = new_pt.y - curLanderLoc.y;
		dx = 0;
		ZeroVelocityComponents (&GLOBAL (velocity));
	}

	new_pt.x = curLanderLoc.x + dx;
	if (new_pt.x < 0)
		new_pt.x += SCALED_MAP_WIDTH << MAG_SHIFT;
	else if (new_pt.x >= SCALED_MAP_WIDTH << MAG_SHIFT)
		new_pt.x -= SCALED_MAP_WIDTH << MAG_SHIFT;
	
	curLanderLoc = new_pt;

	OldContext = SetContext (GetLanderViewContext ());

	BatchGraphics ();

	// Display planet area, accounting for horizontal wrapping if
	// near the edges.
	{
		STAMP s;

		ClearDrawable ();
		s.origin.x = -new_pt.x + (MapSurface.width >> 1);
		s.origin.y = -new_pt.y + (MapSurface.height >> 1);
		s.frame = pSolarSysState->Orbit.TopoZoomFrame;

		DrawStamp (&s);
		s.origin.x += SCALED_MAP_WIDTH << MAG_SHIFT;
		DrawStamp (&s);
		s.origin.x -= SCALED_MAP_WIDTH << (MAG_SHIFT + 1);
		DrawStamp (&s);
	}

	BuildObjectList ();
	
	DrawBatch (DisplayArray, DisplayLinks, 0);

	// Draw the lander while is still alive
	if (pPSD->crew_left || pPSD->damage_index)
	{
		lander_s.origin.x = MapSurface.width >> 1;
		lander_s.origin.y = (MapSurface.height >> 1) + landingOffset;
		lander_s.frame = LanderFrame[0];

		if (landingOffset != ON_THE_GROUND)
		{	// Landing, draw a shadow
			shadow_s.origin.x = lander_s.origin.y + (MapSurface.width >> 1)
					- (MapSurface.height >> 1);//2;
			shadow_s.origin.y = lander_s.origin.y;
			shadow_s.frame = lander_s.frame;
			SetContextForeGroundColor (BLACK_COLOR);
			DrawFilledStamp (&shadow_s);
		}

		if (pPSD->damage_index)
		{	// Direct hit, no shield
			--pPSD->damage_index;
			SetContextForeGroundColor (GetColorMapColor (1, 
						pPSD->DamageColors[pPSD->damage_index]));
			DrawFilledStamp (&lander_s);
		}
		else // No damage -- normal lander	
			DrawStamp (&lander_s);

		if (LONIBBLE (pPSD->shield_hit))
		{	// Was protected by a shield
			Color c = WHITE_COLOR;
			--pPSD->shield_hit;

			shield_s.origin = lander_s.origin;
			shield_s.frame = SetEquFrameIndex (
					LanderFrame[4], lander_s.frame);

			if (isPC (optHazardFade))
			{
				c = GetColorMapColor (1, pPSD->ShieldColors[
						LONIBBLE (pPSD->shield_hit) + (6 *
						HINIBBLE (pPSD->shield_hit))]);
			}
			else
			{
				if (EXTENDED)
					c = GetColorMapColor (1, pPSD->ShieldColors[
						3 + (6 * HINIBBLE (pPSD->shield_hit))]);

				c.a = 32 + 32 * LONIBBLE (pPSD->shield_hit);
			}

			SetContextForeGroundColor (c);
			DrawFilledStamp (&shield_s);
		}		
	}
	
	if (landingOffset == ON_THE_GROUND && pPSD->crew_left
			&& !(lander_flags & NO_COLLISION) 
			&& GetPredLink (DisplayLinks) != END_OF_LIST)
		CheckObjectCollision (END_OF_LIST);

	{
		COUNT i;

		for (i = 0; i < 3; i++)
		{
			POPUP_TEXT *popup = &pPSD->MineralText[i];

			if (!LOBYTE (popup->NumFrames))
				continue;

			--popup->NumFrames;
			SetContextForeGroundColor (GetColorMapColor (
					0x01, pPSD->TextColors[(LOBYTE (popup->NumFrames) >> 1)
					+ (16 * HIBYTE (popup->NumFrames))]));

			if (optLanderView)
			{
				if (popup->ElemPtr)
				{
					popup->Text[0].baseline = 
						DisplayArray[popup->ElemPtr->PrimIndex].Object.Stamp.origin;
					popup->Text[1].baseline = popup->Text[0].baseline;
					popup->Text[2].baseline = popup->Text[1].baseline;
					popup->Text[1].baseline.y += RES_SCALE (7);
					popup->Text[2].baseline.y += RES_SCALE (14);
				}
				else
				{
					popup->Text[0].baseline.x -= dx;
					popup->Text[0].baseline.y -= dy;
					popup->Text[1].baseline.x -= dx;
					popup->Text[1].baseline.y -= dy;
					popup->Text[2].baseline.x -= dx;
					popup->Text[2].baseline.y -= dy;
				}
			}
			font_DrawText (&popup->Text[0]);
			font_DrawText (&popup->Text[1]);
			font_DrawText (&popup->Text[2]);
		}
	}

	if (optLanderView < 2)
		RedrawSurfaceScan (&new_pt);

	if (lander_flags & KILL_CREW)
		DeltaLanderCrew (-1, LIGHTNING_DISASTER);

	if (optLanderView == 0)
	{
		DrawRadarBorder ();
		RotatePlanetSphere (TRUE, NULL);
	}

	if (optLanderView == 3)
	{
		FullScreenLanderCrew ();
		FullScreenCargo ();
	}
	if (mouse_target)
	{
		if (optLanderView)
			DrawPlanetAutopilotTarget ();

		if (optLanderView < 2)
			DrawScanAutopilotTarget ();
	}

	UnbatchGraphics ();

	SetContext (OldContext);
}

static void
animationInterframe (TimeCount *TimeIn, COUNT periods)
{
#define ANIM_FRAME_RATE  (ONE_SECOND / 30)

	while (periods > 0)
	{
		RotatePlanetSphere (TRUE, NULL);

		if (GetTimeCounter () >= *TimeIn + ANIM_FRAME_RATE)
		{
			*TimeIn = GetTimeCounter ();
			periods--;
		}
	}
}

static void
AnimateLaunch (FRAME farray, BOOLEAN isLanding)
{
	RECT r;
	STAMP s;
	COUNT num_frames;
	static TimeCount NextTime, psNextTime;
	TimeCount Now;

	SetContext (PlanetContext);

	r.corner.x = 0;
	r.corner.y = 0;
	r.extent.width = 0;
	r.extent.height = 0;
	s.origin.x = 0;
	s.origin.y = 0;
	s.frame = farray;

	num_frames = GetFrameCount (s.frame);
	NextTime = GetTimeCounter () + (ONE_SECOND / 22);
	psNextTime = GetTimeCounter () + PLANET_SIDE_RATE;
	while (num_frames > 0)
	{
		RotatePlanetSphere (TRUE, &s);

		Now = GetTimeCounter ();

		if (!isLanding && optLanderView == 0 && Now >= psNextTime)
		{
			// 10 to clear the lander off of the screen
			ScrollPlanetSide (0, 0,
					-(MapSurface.height / 2 + RES_SCALE (10)));
			psNextTime = Now + PLANET_SIDE_RATE;
		}

		if (Now >= NextTime)
		{
			NextTime = Now + (ONE_SECOND / 22);
			num_frames--;

			GetFrameRect (s.frame, &r);
			s.frame = IncFrameIndex (s.frame);

			RepairBackRect (&r);
			DrawDefaultPlanetSphere ();

			if (num_frames == 0)
				break;

			DrawStamp (&s);
		}
	}
}

static void
AnimateLanderWarmup (void)
{
	SIZE num_crew;
	STAMP s;
	TimeCount TimeIn = GetTimeCounter ();
	BYTE anchorIndex = ANGLE_TO_FACING (FULL_CIRCLE) << 1;;

	SetContext (LanderContext);

	s.origin = landerUIPoints[0];
	s.frame = SetAbsFrameIndex (LanderFrame[0], anchorIndex + 
			WINDSCREEN_OFFSET);

	DrawStamp (&s);

	animationInterframe (&TimeIn, 2);

	for (num_crew = 0; num_crew < NUM_LANDER_CREW
			&& GLOBAL_SIS (CrewEnlisted); ++num_crew)
	{
		animationInterframe (&TimeIn, 1);

		--GLOBAL_SIS (CrewEnlisted);

		DrawMineralHelpers ();
		if (!optSubmenu)
			DeltaSISGauges (UNDEFINED_DELTA, 0, 0);

		DeltaLanderCrew (1, 0);
	}

	animationInterframe (&TimeIn, 2);

	s.frame = SetAbsFrameIndex (s.frame, anchorIndex + WEAPON_OFFSET);
	if (GET_GAME_STATE (IMPROVED_LANDER_SHOT))
		s.frame = IncFrameIndex (s.frame);
	DrawStamp (&s);

	animationInterframe (&TimeIn, 2);

	s.frame = SetAbsFrameIndex(s.frame, anchorIndex + THRUSTER_OFFSET);
	if (GET_GAME_STATE (IMPROVED_LANDER_SPEED))
		s.frame = IncFrameIndex (IncFrameIndex (s.frame));
	else
	{
		DrawStamp (&s);
		s.frame = IncFrameIndex (s.frame);

		animationInterframe (&TimeIn, 2);
	}
	DrawStamp (&s);

	if (GET_GAME_STATE (IMPROVED_LANDER_CARGO))
	{
		animationInterframe (&TimeIn, 2);

		s.frame = SetAbsFrameIndex(s.frame, anchorIndex + CARGO_OFFSET);
		DrawStamp (&s);
	}

	animationInterframe (&TimeIn, 2);

	PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_DEPARTS),
			NotPositional (), NULL, GAME_SOUND_PRIORITY + 1);
}

static void
InitPlanetSide (POINT pt)
{
	ScanContext = GetScanContext (NULL);
	// Adjust landing location by a random jitter.
#define RANDOM_MISS RES_SCALE (64)
	// Jitter the X landing point.
	pt.x -= RANDOM_MISS - TFB_Random () % (RANDOM_MISS << 1);
	if (pt.x < 0)
		pt.x += (SCALED_MAP_WIDTH << MAG_SHIFT);
	else if (pt.x >= (SCALED_MAP_WIDTH << MAG_SHIFT))
		pt.x -= (SCALED_MAP_WIDTH << MAG_SHIFT);

	// Jitter the Y landing point.
	pt.y -= RANDOM_MISS - TFB_Random () % (RANDOM_MISS << 1);
	if (pt.y < 0)
		pt.y = 0;
	else if (pt.y >= (MAP_HEIGHT << MAG_SHIFT))
		pt.y = (MAP_HEIGHT << MAG_SHIFT) - 1;

	if (optLanderView == 0)
	{
		SetContext (RadarContext);
		SetContextBackGroundColor (BLACK_COLOR);
		ClearSISRect (CLEAR_SIS_RADAR);
		MapSurface = MAKE_EXTENT (RADAR_WIDTH, RADAR_HEIGHT);

		DrawMineralHelpers ();
	}
	else if (optLanderView == 1)
	{
		SetContext (PlanetContext);
		MapSurface = MAKE_EXTENT (SURFACE_WIDTH, SURFACE_HEIGHT);
	}
	else if (optLanderView == 2)
	{
		SetContext (SpaceContext);
		MapSurface = MAKE_EXTENT (SIS_SCREEN_WIDTH, SIS_SCREEN_HEIGHT);
	}
	else
	{
		SetContext (ScreenContext);
		MapSurface = MAKE_EXTENT (SCREEN_WIDTH, SCREEN_HEIGHT);
	}

	curLanderLoc = pt;

	if (isPC (optWhichFonts))
		SetContextFont (TinyFont);
	else
		SetContextFont (TinyFontBold);

	{
		RECT r;

		GetContextClipRect(&r);

		SetTransitionSource(&r);
		BatchGraphics();

		ClearDrawable ();

		if (optLanderView == 2)
			RepairSISBorder ();

		{// Kruzen: expanded with parts from BuildObjectList()
		 // so the objects don't pop up during crossfade
		 // but not run any logic like spawning disasters.
		 // The change is purely cosmetic
			STAMP s;
			HELEMENT hElement, hNextElement;

			ClearDrawable();
			s.origin.x = -pt.x + (MapSurface.width >> 1);
			s.origin.y = -pt.y + (MapSurface.height >> 1);
			s.frame = pSolarSysState->Orbit.TopoZoomFrame;

			DrawStamp(&s);
			s.origin.x += SCALED_MAP_WIDTH << MAG_SHIFT;
			DrawStamp(&s);
			s.origin.x -= SCALED_MAP_WIDTH << (MAG_SHIFT + 1);
			DrawStamp(&s);

			DisplayLinks = MakeLinks (END_OF_LIST, END_OF_LIST);

			for (hElement = GetHeadElement ();
					hElement; hElement = hNextElement)
			{
				ELEMENT *ElementPtr;
				PRIMITIVE *pPrim;

				LockElement (hElement, &ElementPtr);					

				pPrim = &DisplayArray[ElementPtr->PrimIndex];
				pPrim->Object.Stamp.origin.x =
						ElementPtr->next.location.x
						- pt.x + (MapSurface.width >> 1);
				if (pPrim->Object.Stamp.origin.x >=
						(SCALED_MAP_WIDTH << MAG_SHIFT)
						- (MapSurface.width * 3 / 2))
					pPrim->Object.Stamp.origin.x -=
							SCALED_MAP_WIDTH << MAG_SHIFT;
				else if (pPrim->Object.Stamp.origin.x <=
						-((SCALED_MAP_WIDTH << MAG_SHIFT)
							- (MapSurface.width * 3 / 2)))
					pPrim->Object.Stamp.origin.x +=
							SCALED_MAP_WIDTH << MAG_SHIFT;

				pPrim->Object.Stamp.origin.y =
						ElementPtr->next.location.y
						- pt.y + (MapSurface.height >> 1);
				
				InsertPrim (&DisplayLinks, ElementPtr->PrimIndex,
						GetPredLink (DisplayLinks));

				hNextElement = GetSuccElement (ElementPtr);
				UnlockElement (hElement);
			}

			DrawBatch (DisplayArray, DisplayLinks, 0);
		}

		if (optLanderView < 3)
			DrawRadarArea ();

		if (optLanderView)
			ScreenTransition (optScrTrans, &r);

		UnbatchGraphics ();
	}

	SET_GAME_STATE (PLANETARY_LANDING, 1);
}

static void
LanderFire (SIZE facing)
{
#define SHUTTLE_FIRE_WAIT (optLanderView == 0 ? 10 : 14)
	HELEMENT hWeaponElement;
	SIZE wdx, wdy;
	ELEMENT *WeaponElementPtr;
	COUNT angle;

	hWeaponElement = AllocElement ();
	if (hWeaponElement == NULL)
		return;

	LockElement (hWeaponElement, &WeaponElementPtr);

	WeaponElementPtr->playerNr = PS_HUMAN_PLAYER;
	WeaponElementPtr->mass_points = 1;
	WeaponElementPtr->life_span = 12;
	WeaponElementPtr->state_flags = FINITE_LIFE;
	WeaponElementPtr->next.location = curLanderLoc;

	SetPrimType (&DisplayArray[WeaponElementPtr->PrimIndex], STAMP_PRIM);
	DisplayArray[WeaponElementPtr->PrimIndex].Object.Stamp.frame =
			SetAbsFrameIndex (LanderFrame[0],
			/* shot images immediately follow the lander images */
			facing + ANGLE_TO_FACING (FULL_CIRCLE));

	if (CurrentInputState.key[PlayerControls[0]][KEY_UP]
			|| CurrentInputState.key[PlayerControls[0]][KEY_THRUST])
	{
		GetCurrentVelocityComponents (&GLOBAL (velocity), &wdx, &wdy);
	}
	else
	{
		wdx = 0;
		wdy = 0;
	}

	angle = FACING_TO_ANGLE (facing);
	SetVelocityComponents (
		&WeaponElementPtr->velocity,
		COSINE (angle, WORLD_TO_VELOCITY (RES_SCALE (2 * 3))) + wdx,
		SINE (angle, WORLD_TO_VELOCITY (RES_SCALE (2 * 3))) + wdy); 

	UnlockElement (hWeaponElement);

	InsertElement (hWeaponElement, GetHeadElement ());

	PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_SHOOTS),
			NotPositional (), NULL, GAME_SOUND_PRIORITY);
}

static void
put_node (ELEMENT *ElementPtr)
{
	HELEMENT hNodeElement, hShockElement;
	ELEMENT *NodeElementPtr, *ShockElementPtr;
	PRIMITIVE *pPrim;
	NODE_INFO info;

	hNodeElement = AllocElement ();
	if (!hNodeElement)
		return;

	callGenerateForScanType (pSolarSysState,
			pSolarSysState->pOrbitalDesc, ElementPtr->cycle,
			MINERAL_SCAN, &info);

	setNodeNotRetrieved (&pSolarSysState->SysInfo.PlanetInfo,
			MINERAL_SCAN, ElementPtr->cycle);

	ElementPtr->next.location.x >>= MAG_SHIFT;
	ElementPtr->next.location.y >>= MAG_SHIFT;

	CustomMineralDeposit (&info, ElementPtr->turn_wait,
			ElementPtr->thrust_wait, ElementPtr->next.location);

	LockElement (hNodeElement, &NodeElementPtr);

	NodeElementPtr->scan_node =
			MAKE_WORD (MINERAL_SCAN, ElementPtr->cycle + 1);
	NodeElementPtr->playerNr = PS_NON_PLAYER;
	NodeElementPtr->current.location = info.loc_pt;

	SetPrimType (&DisplayArray[NodeElementPtr->PrimIndex], STAMP_PRIM);

	NodeElementPtr->turn_wait = info.type;

	// JMS: Partially scavenged energy blips won't return
	// anymore to original size after leaving planet.
	NodeElementPtr->mass_points = HIBYTE (info.density)
			- pSolarSysState->SysInfo.PlanetInfo.
			PartiallyScavengedList[MINERAL_SCAN][ElementPtr->cycle];

	NodeElementPtr->current.image.frame = SetAbsFrameIndex (
			MiscDataFrame, (NUM_SCANDOT_TRANSITIONS * 2)
			+ ElementCategory (info.type) * 5);
	NodeElementPtr->next.image.frame = SetRelFrameIndex (
			NodeElementPtr->current.image.frame,
			LOBYTE (info.density) + 1);

	DisplayArray[NodeElementPtr->PrimIndex].Object.Stamp.frame =
			IncFrameIndex (NodeElementPtr->next.image.frame);

	NodeElementPtr->next.location.x =
			NodeElementPtr->current.location.x << MAG_SHIFT;
	NodeElementPtr->next.location.y =
			NodeElementPtr->current.location.y << MAG_SHIFT;

	NodeElementPtr->state_flags |= APPEARING;
	SET_GAME_STATE (PLANETARY_CHANGE, 1);

	UnlockElement (hNodeElement);

	PutElement (hNodeElement);

	{
		hShockElement = AllocElement ();
		if (!hShockElement)
			return;

		LockElement (hShockElement, &ShockElementPtr);

		pPrim = &DisplayArray[ShockElementPtr->PrimIndex];

		ShockElementPtr->playerNr = PS_NON_PLAYER;
		ShockElementPtr->mass_points = EARTHQUAKE_DISASTER;
		ShockElementPtr->turn_wait = MAKE_BYTE (2, 2);
		ShockElementPtr->life_span = 4 * LONIBBLE (ShockElementPtr->turn_wait);
		ShockElementPtr->preprocess_func = disaster_animation;
		ShockElementPtr->state_flags = FINITE_LIFE | NONSOLID;
		ShockElementPtr->next.location.x = ElementPtr->next.location.x << MAG_SHIFT;
		ShockElementPtr->next.location.y = ElementPtr->next.location.y << MAG_SHIFT;

		if (isPC (optHazardFade))
			SetPrimType (pPrim, STAMP_PRIM);
		else
			SetPrimType (pPrim, STAMPFILL_PRIM);

		SetPrimColor (pPrim, WHITE_COLOR);

		pPrim->Object.Stamp.frame = SetAbsFrameIndex (
				LanderFrame[EARTHQUAKE_DISASTER], 18);

		UnlockElement (hShockElement);

		PutElement (hShockElement);
	}
}

static void
fly_node (ELEMENT *ElementPtr)
{
	if (ElementPtr->next.location.y < 0)
	{
		ElementPtr->next.location.y = 0;
		ZeroVelocityComponents (&ElementPtr->velocity);
	}
	if (ElementPtr->next.location.y > (MAP_HEIGHT << MAG_SHIFT) - 1)
	{
		ElementPtr->next.location.y = (MAP_HEIGHT << MAG_SHIFT) - 1;
		ZeroVelocityComponents (&ElementPtr->velocity);
	}

	if (ElementPtr->life_span > 1)
	{
		HELEMENT hNodeElement, hShadeElement;
		ELEMENT *NodeElementPtr, *ShadeElementPtr;
		COUNT initial = ElementPtr->mass_points;
		COUNT passed = initial - (ElementPtr->life_span - 1);
		SIZE arc = (4 * passed * (initial - passed)) / initial;
		POINT nextLoc = MAKE_POINT (ElementPtr->next.location.x,
				ElementPtr->next.location.y	- RES_SCALE (arc));

		{
			hShadeElement = AllocElement ();
			if (!hShadeElement)
				return;

			LockElement (hShadeElement, &ShadeElementPtr);

			ShadeElementPtr->playerNr = PS_NON_PLAYER;
			ShadeElementPtr->mass_points = 1;
			ShadeElementPtr->life_span = 1;
			ShadeElementPtr->state_flags = FINITE_LIFE | NONSOLID;
			ShadeElementPtr->next.location.x = nextLoc.x - RES_SCALE (arc);
			ShadeElementPtr->next.location.y = nextLoc.y + RES_SCALE (arc);

			SetPrimType (&DisplayArray[ShadeElementPtr->PrimIndex], STAMPFILL_PRIM);
			SetPrimColor (&DisplayArray[ShadeElementPtr->PrimIndex], 
						BUILD_COLOR_RGBA (0x00, 0x00, 0x00, 0xAF));

			DisplayArray[ShadeElementPtr->PrimIndex].Object.Stamp.frame =
					IncFrameIndex (ElementPtr->next.image.frame);

			UnlockElement (hShadeElement);
			InsertElement (hShadeElement, GetHeadElement ());
		}

		{
			hNodeElement = AllocElement ();
			if (!hNodeElement)
				return;

			LockElement (hNodeElement, &NodeElementPtr);
			

			NodeElementPtr->playerNr = PS_NON_PLAYER;
			NodeElementPtr->mass_points = 1;
			NodeElementPtr->life_span = 1;
			NodeElementPtr->state_flags = FINITE_LIFE | NONSOLID;
			NodeElementPtr->next.location = nextLoc;

			SetPrimType (&DisplayArray[NodeElementPtr->PrimIndex], STAMP_PRIM);
			DisplayArray[NodeElementPtr->PrimIndex].Object.Stamp.frame =
					IncFrameIndex (ElementPtr->next.image.frame);

			UnlockElement (hNodeElement);
			InsertElement (hNodeElement, GetHeadElement ());
		}
	}
	else if (ElementPtr->life_span == 1)
		ZeroVelocityComponents (&ElementPtr->velocity);
	else
		put_node (ElementPtr);	
}

static void
LobMineralNode (COUNT which_node, BYTE type, const COUNT amount)
{
	COUNT dist, angle;
	COUNT deposit_quality_fine, deposit_quality_gross;
	HELEMENT hNodeElement;
	ELEMENT *NodeElementPtr;

	hNodeElement = AllocElement();
	if (hNodeElement == NULL)
		return;

	angle = (COUNT)TFB_Random ();
	dist = ((COUNT)TFB_Random () % 8) + 5;

	deposit_quality_fine = amount * 10;
	if (deposit_quality_fine < 150)
		deposit_quality_gross = 0;
	else if (deposit_quality_fine < 225)
		deposit_quality_gross = 1;
	else
		deposit_quality_gross = 2;

	LockElement (hNodeElement, &NodeElementPtr);

	NodeElementPtr->playerNr = PS_NON_PLAYER;
	NodeElementPtr->mass_points = dist;
	NodeElementPtr->life_span = dist + 1;
	NodeElementPtr->state_flags = FINITE_LIFE | NONSOLID | APPEARING;
	NodeElementPtr->next.location = curLanderLoc;
	NodeElementPtr->cycle = which_node;
	NodeElementPtr->turn_wait = type;
	NodeElementPtr->thrust_wait = amount;
	NodeElementPtr->preprocess_func = fly_node;

	SetPrimType (&DisplayArray[NodeElementPtr->PrimIndex], STAMPFILL_PRIM);
	SetPrimColor (&DisplayArray[NodeElementPtr->PrimIndex], NULL_COLOR);
	NodeElementPtr->current.image.frame = SetAbsFrameIndex (
			MiscDataFrame, (NUM_SCANDOT_TRANSITIONS * 2)
			+ ElementCategory (type) * 5);

	NodeElementPtr->next.image.frame = SetRelFrameIndex (
			NodeElementPtr->current.image.frame,
			LOBYTE (MAKE_WORD (deposit_quality_gross, amount)) + 1);
	DisplayArray[NodeElementPtr->PrimIndex].Object.Stamp.frame =
			IncFrameIndex (NodeElementPtr->next.image.frame);

	SetVelocityVector (&NodeElementPtr->velocity, RES_SCALE (dist >> 1), angle);

	UnlockElement (hNodeElement);

	InsertElement (hNodeElement, GetHeadElement());
}

static void
ScatterDeposits (void)
{
	COUNT i, numDeposits;
	BYTE NumNodesGrabbed;

	if (!optScatterElements || !pPSD->NodeData.NumNodesGrabbed)
		return;

	NumNodesGrabbed = pPSD->NodeData.NumNodesGrabbed;

	numDeposits = callGenerateForScanType (pSolarSysState,
			pSolarSysState->pOrbitalDesc, GENERATE_ALL, MINERAL_SCAN, NULL);

	for (i = numDeposits; i < (numDeposits + NumNodesGrabbed); i++)
	{
		BYTE affix = i - numDeposits;
		double penalty = (double)RangeMinMax (25, 75, TFB_Random ()) / 100;

		if (pPSD->NodeData.NodeAmounts[affix] * penalty < 1)
			continue;

		LobMineralNode (i, pPSD->NodeData.NodeType[affix],
				pPSD->NodeData.NodeAmounts[affix] * penalty);
	}
}

static BOOLEAN
LanderExplosion (void)
{
	HELEMENT hExplosionElement, hPhantomElement;
	ELEMENT *ExplosionElementPtr, *PhantomElementPtr;

	hExplosionElement = AllocElement ();
	if (!hExplosionElement)
		return FALSE;

	LockElement (hExplosionElement, &ExplosionElementPtr);

	ExplosionElementPtr->playerNr = PS_HUMAN_PLAYER;
	ExplosionElementPtr->mass_points = DEATH_EXPLOSION;
	ExplosionElementPtr->state_flags = FINITE_LIFE;
	ExplosionElementPtr->current.location = curLanderLoc;
	ExplosionElementPtr->next.location = curLanderLoc;
	ExplosionElementPtr->preprocess_func = lander_explosion_animation;
	// Animation advances every 3rd frame
	ExplosionElementPtr->turn_wait = MAKE_BYTE (2, 2);
	ExplosionElementPtr->life_span = EXPLOSION_LIFE
			* (LONIBBLE (ExplosionElementPtr->turn_wait) + 1) - 1;

	SetPrimType (&DisplayArray[ExplosionElementPtr->PrimIndex],
			STAMP_PRIM);
	DisplayArray[ExplosionElementPtr->PrimIndex].Object.Stamp.frame =
			SetAbsFrameIndex (LanderFrame[0], 60);

	UnlockElement (hExplosionElement);

	InsertElement (hExplosionElement, GetHeadElement ());


	hPhantomElement = AllocElement ();
	if (!hPhantomElement)
		return FALSE;

	LockElement (hPhantomElement, &PhantomElementPtr);

	PhantomElementPtr->playerNr = PS_HUMAN_PLAYER;
	PhantomElementPtr->mass_points = DEATH_EXPLOSION;
	PhantomElementPtr->state_flags = FINITE_LIFE;
	PhantomElementPtr->current.location = curLanderLoc;
	PhantomElementPtr->next.location = curLanderLoc;
	PhantomElementPtr->preprocess_func = NULL;
	PhantomElementPtr->turn_wait = 0;
	PhantomElementPtr->life_span = 2;

	SetPrimType (&DisplayArray[PhantomElementPtr->PrimIndex],
			STAMP_PRIM);
	DisplayArray[PhantomElementPtr->PrimIndex].Object.Stamp.frame =
			LanderFrame[0];

	UnlockElement (hPhantomElement);

	InsertElement (hPhantomElement, GetHeadElement ());

	PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_DESTROYED),
			NotPositional (), NULL, GAME_SOUND_PRIORITY + 1);

	return TRUE;
}

static BOOLEAN
DoPlanetSide (LanderInputState *pMS)
{
	int cursor =  CURSOR_DISABLE;
	SIZE dx = 0;
	SIZE dy = 0;

#define SHUTTLE_TURN_WAIT (optLanderView == 0 ? 1 : 3)
	if (GLOBAL (CurrentActivity) & CHECK_ABORT)
		return (FALSE);

	if (!pMS->Initialized)
	{
		COUNT landerSpeedNumer;
		COUNT angle;

		pMS->Initialized = TRUE;
		
		turn_wait = 0;
		weapon_wait = 0;

		angle = FACING_TO_ANGLE (GetFrameIndex (LanderFrame[0]));
		landerSpeedNumer = GET_GAME_STATE (IMPROVED_LANDER_SPEED) ?
			WORLD_TO_VELOCITY (2 * RES_SCALE (14)) :
			WORLD_TO_VELOCITY (2 * RES_SCALE (8));

#ifdef FAST_FAST
landerSpeedNumer = WORLD_TO_VELOCITY (RES_SCALE (48));
#endif

		SetVelocityComponents (&GLOBAL (velocity),
				COSINE (angle, landerSpeedNumer) / LANDER_SPEED_DENOM,
				SINE (angle, landerSpeedNumer) / LANDER_SPEED_DENOM);

		return TRUE;
	}
	else if (pPSD->crew_left /* alive and taking off */
			&& ((CurrentInputState.key[PlayerControls[0]][KEY_ESCAPE] ||
			CurrentInputState.key[PlayerControls[0]][KEY_SPECIAL]) ||
			MouseButton (MOUSE_MID) || pPSD->InTransit))
	{
		pPSD->NodeScanner = NUM_SCAN_TYPES;
		return FALSE;
	}

#ifdef DEBUG
	if (PulsedInputState.menu[KEY_DEBUG_2])
	{
		KillLanderCrewSeq (pPSD->crew_left, FALSE);
	}
#endif
	else if (!pPSD->explosion_index) 
	{ // Dead and decayed, wait is over
		return FALSE;
	}		
	else if (!pPSD->crew_left && !pPSD->damage_index)
	{	// Dead, damage dealt, and exploding
		if (pPSD->explosion_index == EXPLOSION_WAIT_FRAMES + EXPLOSION_LIFE * 3)
		{
			if (!LanderExplosion ())
			{	// We could not allocate because the queue was full, but
				// we will get another chance on the next iteration
				log_add (log_Warning, "DoPlanetSide(): could not"
						" allocate explosion element!");
				++pPSD->explosion_index;
			}
			else
			{
				pPSD->NodeScanner = NUM_SCAN_TYPES;
				ScatterDeposits ();
			}
		}
		--pPSD->explosion_index;
	}
	else
	{
		if (pPSD->NodeTimeout)
			pPSD->NodeTimeout--;
		else if (pPSD->crew_left &&	optNodeScanner &&
				PulsedInputState.menu[KEY_MENU_SPECIAL])
		{
			++pPSD->NodeScanner;
			pPSD->NodeScanner &= NUM_SCAN_TYPES;

			if (pPSD->NodeScanner == NUM_SCAN_TYPES)
				PlaySound (
						SetAbsSoundIndex (LanderSounds, DISABLE_VISION),
						NotPositional (), NULL, GAME_SOUND_PRIORITY);
			else
				PlaySound (
						SetAbsSoundIndex (LanderSounds, ENGAGE_VISION),
						NotPositional (), NULL, GAME_SOUND_PRIORITY);

			//XFormColorMap (GetColorMapAddress (
			//		SetAbsColorMapIndex (CommData.AlienColorMap, pPSD->NodeScanner)
			//			), ONE_SECOND / 2); // TODO: implement when surface is paletted
				

			pPSD->NodeTimeout = PLANET_SIDE_RATE;
		}

		if (pPSD->crew_left)
		{
			SIZE index = GetFrameIndex (LanderFrame[0]);
			BATTLE_INPUT_STATE InputState = 0;
			BOOLEAN turn_left, turn_right, thrust, weapon;

			InputState = GetDirectionalJoystickInput (index, 0);

			turn_left = CurrentInputState.key[PlayerControls[0]][KEY_LEFT] ||
					(InputState & BATTLE_LEFT);
			turn_right = CurrentInputState.key[PlayerControls[0]][KEY_RIGHT] ||
					(InputState & BATTLE_RIGHT);
			thrust = CurrentInputState.key[PlayerControls[0]][KEY_THRUST] ||
					CurrentInputState.key[PlayerControls[0]][KEY_UP] ||
					(InputState & BATTLE_THRUST);
			weapon = CurrentInputState.key[PlayerControls[0]][KEY_WEAPON];

			if (optMouseInput == 1 &&
					(optLanderView && MouseInContext (PlanetContext)) ||
					((!optLanderView) && MouseInContext (ScanContext)))
			{
				LanderFaceCursor (&turn_left, &turn_right, &thrust, &weapon);
			}
			if (optMouseInput == 2)
				CalculateAutopilot (&turn_left, &turn_right, &thrust);

			if (turn_wait)
				--turn_wait;
			else if (turn_left || turn_right)
			{
				COUNT landerSpeedNumer;
				COUNT angle;

				if (turn_left)
					--index;
				else if (turn_right)
					++index;

				index = NORMALIZE_FACING (index);
				LanderFrame[0] = SetAbsFrameIndex (LanderFrame[0], index);

				angle = FACING_TO_ANGLE (index);
				landerSpeedNumer = GET_GAME_STATE (IMPROVED_LANDER_SPEED) ?
						WORLD_TO_VELOCITY (RES_SCALE (2 * 14)) :
						WORLD_TO_VELOCITY (RES_SCALE (2 * 8));

#ifdef FAST_FAST
				landerSpeedNumer = WORLD_TO_VELOCITY (RES_SCALE (48));
#endif

				SetVelocityComponents (&GLOBAL (velocity),
						COSINE (angle, landerSpeedNumer)
						/ LANDER_SPEED_DENOM,
						SINE (angle, landerSpeedNumer)
						/ LANDER_SPEED_DENOM);

				turn_wait = SHUTTLE_TURN_WAIT;
			}

			if (!thrust)
			{
				dx = 0;
				dy = 0;
			}
			else
				GetNextVelocityComponents (&GLOBAL (velocity), &dx, &dy, 1);

			if (weapon_wait)
				--weapon_wait;
			else if (weapon)
			{
				LanderFire (index);

				weapon_wait = SHUTTLE_FIRE_WAIT;
				if (GET_GAME_STATE (IMPROVED_LANDER_SHOT))
					weapon_wait >>= 1;
			}
		}
	}
	
	ScrollPlanetSide (dx, dy, ON_THE_GROUND);

	if (DIF_HARD)
	{
		static TimeCount TimeOutClock;
		TimeCount Now = GetTimeCounter ();

		if (Now >= TimeOutClock)
		{
			GameClockTick ();
			TimeOutClock = Now + CLOCK_FRAME_RATE;
		}
	}


	SleepThreadUntil (pMS->NextTime);
	// NOTE: The rate is not stabilized
	pMS->NextTime = GetTimeCounter () + PLANET_SIDE_RATE;

	if (SetMouseContext (ScreenContext))
	{
		CONTEXT view_context = GetLanderViewContext ();

		if ((optLanderView && MouseInContext (view_context))
			|| (optLanderView < 2 && MouseInContext (ScanContext)))
		{
			cursor = CURSOR_CROSSHAIR;
		}
		else
			cursor = CURSOR_POINTER;

		if (optMouseInput == 2)
		{
			if (optLanderView && MouseInContext (view_context))
			{
				POINT mouse_pos = GetMousePlanetCoords ();
				HELEMENT found_node = FindNearestNode (mouse_pos);

				if (found_node)
					cursor = CURSOR_CROSSHAIR_HILITE;

				if (CurrentInputState.menu[MOUSE_BTN_LEFT])
					SetAutoPilot (found_node, mouse_pos);
			}
			
			if (optLanderView < 2 && MouseInContext (ScanContext))
			{
				POINT mouse_pos = GetMouseScanCoords ();
				HELEMENT found_node = FindNearestNode (mouse_pos);

				if (found_node)
					cursor = CURSOR_CROSSHAIR_HILITE;

				if (PulsedInputState.menu[MOUSE_BTN_LEFT])
					SetAutoPilot (found_node, mouse_pos);
			}

			if (MouseButton (MOUSE_RGT))
			{
				FlushInput ();
				KillAutopilot ();
			}
		}
	}

	UQM_SetCursor (cursor);

	return TRUE;
}

void
MaskLanderGraphics (void)
{
	BYTE currFlagState;

	if (!optShowUpgrades)
		return;

	currFlagState = (GET_GAME_STATE (IMPROVED_LANDER_SHOT) << 0) +
		(GET_GAME_STATE (IMPROVED_LANDER_SPEED) << 1) +
		(GET_GAME_STATE (IMPROVED_LANDER_CARGO) << 2);

	if (currFlagState != LanderUpgradesFlag)
	{
		COUNT i,j;
		FRAME mods = CaptureDrawable (LoadGraphic (LANDER_MODS_PMAP_ANIM));
		FRAME lander;
		FRAME mask;
		DrawMode mode = MAKE_DRAW_MODE (DRAW_REPLACE, DRAW_FACTOR_1);

		// Reload landersprites for remasking
		DestroyDrawable (ReleaseDrawable (LanderFrame[0]));
		LanderFrame[0] = 
			CaptureDrawable (LoadGraphic (LANDER_MASK_PMAP_ANIM));

		LanderUpgradesFlag = currFlagState;

		for (j = 0; j < 3; j++)
		{
			if (currFlagState & (1 << j))
			{
				for (i = 0; i < 16; i++)
				{
					mask = SetAbsFrameIndex (mods, i + (j * 16));
					lander = SetAbsFrameIndex (LanderFrame[0], i);
					ApplyMask (mask, lander, mode, NULL);
				}
			}
		}

		DestroyDrawable (ReleaseDrawable (mods));
		mods = 0;
	}	
}

void
FreeLanderData (void)
{
	COUNT i;
	COUNT landerFrameCount;

	if (LanderFrame[0] == NULL)
		return;

	for (i = 0; i < NUM_ORBIT_THEMES; ++i)
	{
		DestroyMusic (OrbitMusic[i]);
		OrbitMusic[i] = 0;
	}

	DestroySound (ReleaseSound (LanderSounds));
	LanderSounds = 0;

	landerFrameCount = ARRAY_SIZE (LanderFrame);
	for (i = 0; i < landerFrameCount; ++i)
	{
		DestroyDrawable (ReleaseDrawable (LanderFrame[i]));
		LanderFrame[i] = 0;
	}

	LanderUpgradesFlag = 0;
}

void
LoadLanderData (void)
{
	if (LanderFrame[0] != 0)
		return;

	LanderFrame[0] =
			CaptureDrawable (LoadGraphic (LANDER_MASK_PMAP_ANIM));
	LanderFrame[1] =
			CaptureDrawable (LoadGraphic (QUAKE_MASK_PMAP_ANIM));
	LanderFrame[2] =
			CaptureDrawable (LoadGraphic (LIGHTNING_MASK_ANIM));
	LanderFrame[3] =
			CaptureDrawable (LoadGraphic (LAVA_MASK_PMAP_ANIM));
	LanderFrame[4] =
			CaptureDrawable (LoadGraphic (LANDER_SHIELD_MASK_ANIM));
	LanderFrame[5] =
			CaptureDrawable (LoadGraphic (LANDER_LAUNCH_MASK_PMAP_ANIM));
	LanderFrame[6] =
			CaptureDrawable (LoadGraphic (LANDER_RETURN_MASK_PMAP_ANIM));

	LanderUpgradesFlag = 0;
	
	LanderSounds = CaptureSound (LoadSound (LANDER_SOUNDS));

	{
		COUNT i;

		for (i = 0; i < num_orbit_themes (); ++i)
			OrbitMusic[i] = load_orbit_theme (i);
	}
}

BYTE
SetPlanetMusic (BYTE planet_type)
{
	BYTE OrbitNum = planet_type % num_orbit_themes ();
	LanderMusic = OrbitMusic[OrbitNum];

	return !(opt3doMusic || optRemixMusic || optVolasMusic) ? 0 : OrbitNum;
}

static void
ReturnToOrbit (void)
{
	CONTEXT OldContext;
	RECT r;

	if (optLanderView)
	{
		OldContext = SetContext (PlanetContext);
		GetContextClipRect (&r);

		SetTransitionSource (&r);
		BatchGraphics ();

		if (optLanderView == 2)
			RepairSISBorder ();

		if (optLanderView == 3)
		{
			DrawSISFrame ();
			DrawStatusMessage ("FARTS");
			DrawMineralHelpers ();
			DrawMenuStateStrings (PM_MIN_SCAN, DISPATCH_SHUTTLE);
		}

		DrawStarBackGround ();
		DrawDefaultPlanetSphere ();
		DrawPlanetSurfaceBorder ();
		RedrawSurfaceScan (NULL);
		ScreenTransition (optScrTrans, &r);
		UnbatchGraphics ();
	}
	else
	{
		InitLanderUI (0, OPT_PC, FALSE);
		OldContext = SetContext (RadarContext);

		BatchGraphics ();
		ClearDrawable ();
		DrawRadarBorder ();

		RedrawSurfaceScan (NULL);
		UnbatchGraphics ();		
	}

	SetContext (OldContext);
}

static void
IdlePlanetSide (LanderInputState *inputState, TimeCount howLong)
{
#define IDLE_OFFSET
	TimeCount TimeOut = GetTimeCounter () + howLong;

	while (GetTimeCounter () < TimeOut)
	{
		// 10 to clear the lander off of the screen
		ScrollPlanetSide (0, 0, -(MapSurface.height / 2 + RES_SCALE (10)));
		SleepThreadUntil (inputState->NextTime);
		inputState->NextTime += PLANET_SIDE_RATE;
	}
}

static void
LandingTakeoffSequence (LanderInputState *inputState, BOOLEAN landing)
{
// We cannot solve a quadratic equation in a macro, so use a sensible max
#define MAX_OFFSETS  20
// RES_SCALE (10) to clear the lander off of the screen
#define DISTANCE_COVERED RES_DESCALE (MapSurface.height / 2 + RES_SCALE (10))
	int landingOfs[MAX_OFFSETS];
	int start;
	int end;
	int delta;
	int index;

	// Produce smooth acceleration deltas from a simple 1..x progression
	delta = 0;
	for (index = 0; index < MAX_OFFSETS && delta < DISTANCE_COVERED;
			++index)
	{
		delta += index + 1;
		landingOfs[index] = -RES_SCALE (delta);
	}
	assert (delta >= DISTANCE_COVERED && "Increase MAX_OFFSETS!");

	if (landing)
	{
		start = index - 1;
		end = -1;
		delta = -1;
	}
	else
	{	// takeoff
		start = 0;
		end = index;
		delta = +1;
	}

	if (landing)
		IdlePlanetSide (inputState, ONE_SECOND);

	// Draw the landing/takeoff lander positions
	for (index = start; index != end; index += delta)
	{		
		ScrollPlanetSide (0, 0, landingOfs[index]);
		SleepThreadUntil (inputState->NextTime);
		inputState->NextTime += PLANET_SIDE_RATE;
	}

	if (!landing)
		IdlePlanetSide (inputState, ONE_SECOND / 2);

	pPSD->FullscreenUI.CrewTimeOut = 0;
	pPSD->FullscreenUI.CargoTimeOut = 0;
}

void
SetLanderTakeoff (void)
{
	assert (pPSD != NULL);
	if (pPSD)
		pPSD->InTransit = TRUE;
}

//Kills the passed amount of crew.Turns off lander collision
// and can play special sounds during Fwiffo encounter.Kills every other
// frame, randomizes the damage_index.Updates planetside viewand controls
// batching during this sequence.
bool
KillLanderCrewSeq (COUNT numKilled, BOOLEAN extraSFX)
{
	BYTE damage_ticks = numKilled;
	TimeCount timeout;
	COUNT gfx_batching = GetBatchCount ();

	if (damage_ticks > pPSD->crew_left)
	{// do not kill more than we currently have
		damage_ticks = pPSD->crew_left;
	}

	// We cannot kill anyone at all if god mode enabled
	if (optGodModes >= OPTVAL_INF_HEALTH)
		damage_ticks = 0;

	// Double for "every other tick"
	damage_ticks <<= 1;

	timeout = GetTimeCounter () + PLANET_SIDE_RATE;
	lander_flags |= NO_COLLISION;
	
	// Since it's called from inside ScrollPlanetSide() - we need to
	// unbatch first
	if (gfx_batching)
		UnbatchGraphics ();

	while (damage_ticks--)
	{
		if (damage_ticks & 1)
		{
			if (extraSFX)
				PlaySound (SetAbsSoundIndex (LanderSounds, FWIFFO_FIRE),
					NotPositional (), NULL, GAME_SOUND_PRIORITY);
		}
		else
		{
			if (extraSFX)
				PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_HULL_HIT),
					NotPositional (), NULL, GAME_SOUND_PRIORITY);
			DeltaLanderCrew (-1, LANDER_INJURED);
		}

		if (!damage_ticks)
			pPSD->damage_index = 0;
		else
			pPSD->damage_index = (TFB_Random () % 5) + 2;

		if (pPSD->crew_left)
		{// if we died here - pass the control to main loop to 
		 // handle explosion correctly
			ScrollPlanetSide (0, 0, ON_THE_GROUND);
			SleepThreadUntil (timeout);
			timeout = GetTimeCounter () + PLANET_SIDE_RATE;
		}		
	}

	lander_flags &= ~NO_COLLISION;

	if (gfx_batching)// Restore batching
		BatchGraphics ();

	return pPSD->crew_left > 0;
}

// Maps a temperature to a (0-7) hazard rating.
// Thermal hazards aren't exposed to the user as a hazard number,
// but the code still works with them that way.
unsigned int
GetThermalHazardRating (int temp)
{
	static const int tempBreakpoints[] =
			{ 50, 100, 150, 250, 350, 550, 800 };
	const size_t numBreakpoints = ARRAY_SIZE (tempBreakpoints);
	unsigned i;

	for (i = 0; i < numBreakpoints; ++i)
	{
		if (temp < tempBreakpoints[i])
			return i;
	}

	return (unsigned int)numBreakpoints;
}

static BYTE
GetHazardChance (int hazardType, unsigned HazardRating)
{
	BYTE TectonicsChanceTab[] = {0, 0, 1*3, 2*3, 4*3,  8*3, 16*3, 32*3};
	BYTE WeatherChanceTab  [] = {0, 0, 1*3, 2*3, 3*3,  6*3, 12*3, 24*3};
	BYTE FireChanceTab     [] = {0, 0, 1*3, 2*3, 4*3, 12*3, 24*3, 48*3};

	if (DIF_HARD)
	{
		TectonicsChanceTab[1] = 1;
		WeatherChanceTab[1] = 1;
	}

	switch (hazardType)
	{
		case EARTHQUAKE_DISASTER:
			return TectonicsChanceTab[HazardRating];
		case LIGHTNING_DISASTER:
			return WeatherChanceTab[HazardRating];
		case LAVASPOT_DISASTER:
			return FireChanceTab[HazardRating];
	}

	return 0;
}

void
PlanetSide (POINT planetLoc)
{
	SIZE index;
	LanderInputState landerInputState;
	PLANETSIDE_DESC PSD;
	BYTE textColors[NUM_TEXT_FRAMES << 2] = LANDER_TEXT_COLOR_TABLE;
	BYTE damageColors[NUM_DAMAGE_COLORS] = LANDER_DAMAGE_COLOR_TABLE;
	BYTE shieldColors[NUM_SHIELD_COLORS] = LANDER_SHIELD_COLOR_TABLE;
	
	DirJoyActive = TRUE;

	memset (&PSD, 0, sizeof (PSD));
	PSD.InTransit = TRUE;

	// Set our chances of hazards occurring.
	PSD.TectonicsChance = GetHazardChance (EARTHQUAKE_DISASTER,
			pSolarSysState->SysInfo.PlanetInfo.Tectonics);
	PSD.WeatherChance = GetHazardChance (LIGHTNING_DISASTER,
			pSolarSysState->SysInfo.PlanetInfo.Weather);
	PSD.FireChance = GetHazardChance (LAVASPOT_DISASTER,
			GetThermalHazardRating (
				pSolarSysState->SysInfo.PlanetInfo.SurfaceTemperature));

	PSD.ElementLevel = GetStorageBayCapacity ()
			- GLOBAL_SIS (TotalElementMass);
	PSD.MaxElementLevel = MAX_SCROUNGED;
	if (GET_GAME_STATE (IMPROVED_LANDER_CARGO))
		PSD.MaxElementLevel <<= 1;
	if (PSD.ElementLevel < PSD.MaxElementLevel)
		PSD.MaxElementLevel = PSD.ElementLevel;
	PSD.ElementLevel = 0;
	PSD.PopupCount = 0;
	PSD.CurrElement = NULL;

	for (index = 0; index < 3; index++)
	{
		PSD.MineralText[index].ElemPtr = NULL;
		PSD.MineralText[index].Text[0].align = ALIGN_CENTER;
		PSD.MineralText[index].Text[0].pStr = PSD.MineralText[index].AmountBuf;
		PSD.MineralText[index].Text[1] = PSD.MineralText[index].Text[0];
		PSD.MineralText[index].Text[2] = PSD.MineralText[index].Text[1];
	}

	memcpy (PSD.TextColors, textColors, sizeof (PSD.TextColors));
	memcpy (PSD.DamageColors, damageColors, sizeof (PSD.DamageColors));
	memcpy (PSD.ShieldColors, shieldColors, sizeof (PSD.ShieldColors));
	
	pPSD = &PSD;
	
	index = NORMALIZE_FACING (TFB_Random ());
	LanderFrame[0] = SetAbsFrameIndex (LanderFrame[0], index);
	PSD.crew_left = 0;
	PSD.damage_index = 0;
	PSD.shield_hit = 0;
	PSD.explosion_index = EXPLOSION_WAIT_FRAMES + EXPLOSION_LIFE * 3;

	PSD.FullscreenUI.CrewTimeOut = 0;
	PSD.FullscreenUI.CargoTimeOut = 0;

	PSD.NodeScanner = NUM_SCAN_TYPES;
	PSD.NodeTimeout = 0;

	AnimateLanderWarmup ();
	AnimateLaunch (LanderFrame[5], TRUE);

	InitPlanetSide (planetLoc);

	landerInputState.NextTime = GetTimeCounter () + PLANET_SIDE_RATE;
	LandingTakeoffSequence (&landerInputState, TRUE);
	PSD.InTransit = FALSE;

	landerInputState.Initialized = FALSE;
	landerInputState.InputFunc = DoPlanetSide;
	SetMenuSounds (MENU_SOUND_NONE, MENU_SOUND_NONE);

	DoInput (&landerInputState, FALSE);

	if (!(GLOBAL (CurrentActivity) & CHECK_ABORT))
	{
		if (PSD.crew_left == 0)
		{
			--GLOBAL_SIS (NumLanders);
			if (!optSubmenu)
				DrawLanders ();

			ReturnToOrbit ();
		}
		else
		{
			PSD.InTransit = TRUE;
			PlaySound (SetAbsSoundIndex (LanderSounds, LANDER_RETURNS),
					NotPositional (), NULL, GAME_SOUND_PRIORITY + 1);

			LandingTakeoffSequence (&landerInputState, FALSE);

			if (optLanderView)
				ReturnToOrbit ();

			AnimateLaunch (LanderFrame[6], FALSE);
			if (!optSubmenu)
				DeltaSISGauges (PSD.crew_left, 0, 0);
			else
			{// Get the crew from landers back but not draw anything
				COUNT CrewCapacity = GetCrewPodCapacity ();
				GLOBAL_SIS(CrewEnlisted) += PSD.crew_left;
				if (GLOBAL_SIS(CrewEnlisted) > CrewCapacity)
					GLOBAL_SIS(CrewEnlisted) = CrewCapacity;
			}

			if (PSD.ElementLevel)
			{
				for (index = 0; index < NUM_ELEMENT_CATEGORIES; ++index)
				{
					GLOBAL_SIS (ElementAmounts[index]) +=
							PSD.ElementAmounts[index];
					GLOBAL_SIS (TotalElementMass) +=
							PSD.ElementAmounts[index];
				}
				if (!optSubmenu)
					DrawStorageBays (FALSE);
			}

			GLOBAL_SIS (TotalBioMass) += PSD.BiologicalLevel;

			if (!optLanderView)
			{
				ReturnToOrbit ();
				InitLanderUI (0, OPT_PC, FALSE);
			}
		}
	}

	pPSD = NULL;

	{
		HELEMENT hElement, hNextElement;

		for (hElement = GetHeadElement ();
				hElement; hElement = hNextElement)
		{
			ELEMENT *ElementPtr;

			LockElement (hElement, &ElementPtr);
			hNextElement = _GetSuccLink (ElementPtr);
			if (ElementPtr->state_flags & FINITE_LIFE)
			{
				UnlockElement (hElement);

				RemoveElement (hElement);
				FreeElement (hElement);

				continue;
			}
			UnlockElement (hElement);
		}
	}

	ZeroVelocityComponents (&GLOBAL (velocity));
	SetMenuSounds (MENU_SOUND_ARROWS, MENU_SOUND_SELECT);

	DirJoyActive = FALSE;
}

static void
DrawMinDatText (void)
{
	TEXT text;
	RECT rect;
	Color OldColor;
	FONT OldFont;

	if (!strlen (GAME_STRING (STATUS_STRING_BASE + 20)) ||
			!strlen (GAME_STRING (STATUS_STRING_BASE + 21)))
		return;

	rect.corner.x = RES_SCALE (5);
	rect.corner.y = RADAR_HEIGHT - RES_SCALE (7);
	rect.extent.width = RES_SCALE (46);
	rect.extent.height = RES_SCALE (6);

	OldFont = SetContextFont (TinyFontBold);
	OldColor = SetContextForeGroundColor (LAND_STAT_MIN_COLOR);
	text.align = ALIGN_LEFT;
	text.baseline.x = rect.corner.x + RES_SCALE (1);
	text.baseline.y = rect.corner.y + rect.extent.height;
	text.pStr = GAME_STRING (STATUS_STRING_BASE + 20); // MIN
	text.CharCount = (COUNT)~0;

	font_DrawText (&text);

	SetContextForeGroundColor (LAND_STAT_DAT_COLOR);
	text.align = ALIGN_RIGHT;
	text.baseline.x = rect.corner.x + rect.extent.width - RES_SCALE (1);
	text.pStr = GAME_STRING (STATUS_STRING_BASE + 21); // DAT
	text.CharCount = (COUNT)~0;

	font_DrawText (&text);

	SetContextFont (OldFont);
	SetContextForeGroundColor (OldColor);
}

CONTEXT
CreatePCLanderContext (void)
{
	CONTEXT oldContext;
	CONTEXT context;
	RECT r;

	// PCLanderContext rect is relative to SpaceContext
	oldContext = SetContext (SpaceContext);
	GetContextClipRect (&r);

	context = CreateContext ("PCLanderContext");
	SetContext (context);
	SetContextFGFrame (Screen);
	r.corner.x += (r.extent.width - MAP_WIDTH)
			+ (SAFE_X * 2 + SAFE_NUM_SCL (1));
	r.corner.y += r.extent.height - MAP_HEIGHT;
	r.extent.width = RES_SCALE (UQM_MAP_WIDTH - SC2_MAP_WIDTH) - SIS_ORG_X
			+ SAFE_POS (1);
	r.extent.height = MAP_HEIGHT;
	SetContextClipRect (&r);

	SetContext (oldContext);

	return context;
}

CONTEXT
GetPCLanderContext ()
{
	if (!PCLanderContext)
	{
		PCLanderContext = CreatePCLanderContext ();
	}

	return PCLanderContext;
}

void
DestroyPCLanderContext (void)
{
	if (PCLanderContext)
	{
		DestroyContext (PCLanderContext);
		PCLanderContext = NULL;
	}
}

void
InitLanderUI (BYTE LanderFlags, BYTE Platform, BOOLEAN Blank)
{
	RECT r;
	COUNT bars, scrounged;
	Color oldColor;

	if (!LanderFlags)
	{
		LanderFlags = GET_GAME_STATE (LANDER_SHIELDS) |
				GET_GAME_STATE (IMPROVED_LANDER_CARGO) << IMPROVED_CARGO;
	}

	if (Platform == OPT_3DO)
	{
		LanderContext = RadarContext;
		landerUIPoints[0] = MAKE_POINT (RES_SCALE (28), RES_SCALE (12));
		landerUIPoints[1] = MAKE_POINT (RES_SCALE (11), RES_SCALE (35));
		landerUIPoints[2] = MAKE_POINT (RES_SCALE (7), RES_SCALE (5));
		landerUIPoints[3] = MAKE_POINT (RES_SCALE (40), RES_SCALE (5));

		num_crew_rows = 2;
		num_crew_cols = 6;

		bars = 50;
		scrounged = 50;
	}
	else if (Platform == OPT_PC)
	{
		LanderContext = GetPCLanderContext (NULL);
		landerUIPoints[0] = MAKE_POINT (RES_SCALE (13), RES_SCALE (10));
		landerUIPoints[1] = MAKE_POINT (RES_SCALE (6), RES_SCALE (39));
		landerUIPoints[2] = MAKE_POINT (RES_SCALE (4), RES_SCALE (45));
		landerUIPoints[3] = MAKE_POINT (RES_SCALE (14), RES_SCALE (45));

		num_crew_rows = 4;
		num_crew_cols = 3;

		bars = 65;
		scrounged = 64;
	}
	else
	{
		log_add (log_Warning, "ERROR: InitLanderUI "
			"unsupported Platform ID (%d)", (int)Platform);
		return;
	}

	SetContext (LanderContext);	
	GetContextClipRect (&r);
	//r.corner = MAKE_POINT (0, 0);
	oldColor = SetContextBackGroundColor (BLACK_COLOR);
	BatchGraphics ();
	ClearDrawable ();

	if (Blank)
	{
		UnbatchGraphics ();
		return;
	}	
	
	if (GLOBAL_SIS (NumLanders) || LanderFlags)
	{
		BYTE capacity_shift = 0;
		STAMP s;
		COUNT crewCount;
		BYTE anchorIndex = ANGLE_TO_FACING (FULL_CIRCLE) << 1;
		COUNT free_space = GetStorageBayCapacity () 
				- GLOBAL_SIS (TotalElementMass);

		s.origin = landerUIPoints[0]; /* set up powered-down lander */

		s.frame = SetAbsFrameIndex (LanderFrame[0], anchorIndex);
		DrawStamp (&s);

		for (crewCount = 0; crewCount < NUM_LANDER_CREW; crewCount++)
		{
			if (GLOBAL_SIS (CrewEnlisted) > crewCount && 
					(LanderFlags & OVERRIDE_LANDER_FLAGS))
				DrawCrewmanIcon (LANDERSEAT_ALIVE, crewCount);
			else
				DrawCrewmanIcon (LANDERSEAT_EMPTY, crewCount);
		}

		if (LanderFlags & OVERRIDE_LANDER_FLAGS)
		{
			s.frame = SetAbsFrameIndex (s.frame, anchorIndex + 
					WINDSCREEN_OFFSET);
			DrawStamp (&s);

			s.frame = SetAbsFrameIndex (s.frame, anchorIndex + 
					WEAPON_OFFSET);
			if (LanderFlags & (1 << IMPROVED_SHOT))
				s.frame = IncFrameIndex (s.frame);			
			DrawStamp (&s);

			s.frame = SetAbsFrameIndex (s.frame, anchorIndex + 
					THRUSTER_OFFSET);
			if (LanderFlags & (1 << IMPROVED_SPEED))
				s.frame = IncFrameIndex (IncFrameIndex (s.frame));
			else
			{
				DrawStamp (&s);
				s.frame = IncFrameIndex (s.frame);
			}
			DrawStamp (&s);

			if (LanderFlags & (1 << IMPROVED_CARGO))
			{
				s.frame = SetAbsFrameIndex (s.frame, anchorIndex +
						CARGO_OFFSET);
				DrawStamp (&s);
			}
		}

		capacity_shift = (LanderFlags >> IMPROVED_CARGO) & 1;

		s.frame = SetAbsFrameIndex (s.frame, anchorIndex + GAUGE_OFFSET +
				(Platform == OPT_PC ? 2 : 0));
		s.origin = MAKE_POINT (RES_SCALE (1), RES_SCALE (1));

		DrawStamp (&s);

		s.frame = IncFrameIndex (s.frame);
		s.origin = MAKE_POINT (r.extent.width - RES_SCALE (1) - 
				GetFrameWidth (s.frame), RES_SCALE (1));

		DrawStamp (&s);

		if ((int)free_space < (int)(MAX_SCROUNGED << capacity_shift))
		{
			RECT blackOut;
			COUNT i, barHeight;

			barHeight = RES_SCALE (bars - ((free_space >> capacity_shift) * 
						bars / scrounged));

			if (barHeight == RES_SCALE (bars))
				barHeight = GetFrameHeight (s.frame);

			blackOut.corner = MAKE_POINT (RES_SCALE (1), RES_SCALE (1));
			blackOut.extent.width = GetFrameWidth (s.frame);
			blackOut.extent.height = barHeight;
			SetContextForeGroundColor (BLACK_COLOR);
			DrawFilledRectangle (&blackOut);

			if (Platform == OPT_PC)
			{
				blackOut.extent = MAKE_EXTENT (RES_SCALE (1), RES_SCALE (1));
				SetContextForeGroundColor (GetColorMapColor (0x01, 0x20));

				for (i = 0; i < barHeight; i += RES_SCALE (2))
				{
					DrawFilledRectangle (&blackOut);
					blackOut.corner.y += RES_SCALE (2);
				}
			}
		}

		if (Platform == OPT_3DO)
			DrawMinDatText ();

		s.origin = landerUIPoints[2];
		s.frame = SetAbsFrameIndex (s.frame, anchorIndex + SHIELD_OFFSET);
		if (LanderFlags & (1 << EARTHQUAKE_DISASTER))
			DrawStamp (&s);
		s.origin.y += GetFrameHeight (s.frame) + RES_SCALE (3 - Platform);
		s.frame = IncFrameIndex (s.frame);
		if (LanderFlags & (1 << BIOLOGICAL_DISASTER))
			DrawStamp (&s);
		s.origin = landerUIPoints[3];
		s.frame = IncFrameIndex (s.frame);
		if (LanderFlags & (1 << LIGHTNING_DISASTER))
			DrawStamp (&s);
		s.origin.y += GetFrameHeight(s.frame) + RES_SCALE (3 - Platform);
		s.frame = IncFrameIndex (s.frame);
		if (LanderFlags & (1 << LAVASPOT_DISASTER))
			DrawStamp (&s);
	}

	UnbatchGraphics ();
	SetContextBackGroundColor (oldColor);
}

BOOLEAN
IsPlanetSideActive ()
{
	return pPSD != NULL;
}