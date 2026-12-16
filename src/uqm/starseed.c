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

#include "starseed.h"

#include "libs/log.h"
#include "planets/planets.h"
#include "libs/strings/strintrn.h"
#include <time.h>

RandomContext *StarGenRNG;
PORTAL_LOCATION portal_map[NUM_HYPER_VORTICES + 1] = { 0 };

static BOOLEAN
PointSet (POINT pt)
{
	return (pt.x != ~0 || pt.y != ~0);
}

static void
UnSetPoint (POINT *pt)
{
	pt->x = pt->y = ~0;
}

static STAR_DESC *
FindNearest (STAR_DESC *starmap, POINT pt, BOOLEAN constellation)
{
	COUNT index, star_id;
	DWORD min_dist;

	if (!starmap || !PointSet (pt))
		return NULL;

	star_id = 0;
	min_dist = MAX_X_UNIVERSE * MAX_Y_UNIVERSE;

	for (index = 0; index < NUM_SOLAR_SYSTEMS; index++)
	{
		COORD dx = starmap[index].star_pt.x - pt.x;
		COORD dy = starmap[index].star_pt.y - pt.y;
		DWORD sq_dist = (dx * dx) + (dy * dy);

		if (sq_dist < min_dist && (starmap[index].Prefix > 0 || !constellation))
		{
			min_dist = sq_dist;
			star_id = index;
		}
	}

	return &(starmap[star_id]);
}

STAR_DESC *
FindNearestStar (STAR_DESC *starmap, POINT pt)
{
	return (starmap ? FindNearest (starmap, pt, FALSE) : NULL);
}

STAR_DESC *
FindNearestConstellation (STAR_DESC *starmap, POINT pt)
{
	return (starmap ? FindNearest (starmap, pt, TRUE) : NULL);
}

// plot_map is a global item (like star_map) that keeps track of the location
// on the star map of each plot item's location, like SOL or the SAMATRA.
// It is populated first (default plot lengths from InitPlot, or write your own)
// and can be added to with further AddPlot calls.  Then it is used during
// SeedPlot which sets the starmap locations.  After this point it is kept
// globally to help with the creation/location fleets, dialog generation, and
// any time the game needs to reference these "set" locations.
//
// Plot location is a structure that contains the coordinates assigned to each
// plot (once chosen), as well as a pointer to the located star in the star map.
// Uses dist_sq to store the min and max distance squared to other plots.
// Keeps a running tally of the "plot weight" of each plot when the min/max
// distances are set.
// The COORDS are initialized with {~0, ~0}, the rest 0.
// Plot ID 0 (ARILOU_DEFINED) is ARILOU_HYPERSPACE_PORTAL location.
PLOT_LOCATION plot_map[NUM_PLOTS] = { 0 };
//PLOT_LOCATION plot_map[NUM_PLOTS] = {[0 ... (NUM_PLOTS - 1)] =
//		{{~0, ~0}, NULL, {[0 ... (NUM_PLOTS - 1)] = 0}}};

#define VORTEX_SCALE 20     // From the starmap; scales vortex distances
#define MIN_PORTAL 2000     // The min distance between portals (exits)
#define MIN_VORTEX 150      // The min distance between vorticies in QS
#define MIN_PORTAL_SOL 500  // The min distance between SOL and portal 0
#define MAX_PORTAL_SOL 1000 // The max distance between SOL and portal 0

// portal_map and portalmap_array work exactly like star_map and starmap_array
// but for Quasispace.  We use this static one here for reference to initialize
// the global portal_map to the default Prime Seed values.
// These are called Hyperspace Vortices (Vortex) when in Quasispace,
// and Quasispace Portals when in Hyperspace (all of these are exit only)
// The recurring 2-way Portal/Vortex is ARILOU_DEFINED plot loc and 5000x5000

#define QUASI_CENTER 5000
#define CALC_VORTEX(a) ((a * VORTEX_SCALE) + QUASI_CENTER)

static PORTAL_LOCATION portalmap_array[NUM_HYPER_VORTICES + 1] =
	{
			{ { 4091, 7748 }, { CALC_VORTEX (-12), CALC_VORTEX (-21) }, NULL },
			{ { 3184, 4906 }, { CALC_VORTEX (  1), CALC_VORTEX (-20) }, NULL },
			{ { 9211, 6104 }, { CALC_VORTEX (-16), CALC_VORTEX (-18) }, NULL },
			{ { 5673, 1207 }, { CALC_VORTEX (  8), CALC_VORTEX (-17) }, NULL },
			{ { 1910,  926 }, { CALC_VORTEX (  3), CALC_VORTEX (-13) }, NULL },
			{ { 8607,  151 }, { CALC_VORTEX (-21), CALC_VORTEX ( -4) }, NULL },
			{ {   50, 1647 }, { CALC_VORTEX ( -4), CALC_VORTEX ( -4) }, NULL },
			{ { 6117, 4131 }, { CALC_VORTEX (-12), CALC_VORTEX ( -2) }, NULL },
			{ { 5658, 9712 }, { CALC_VORTEX (-26), CALC_VORTEX (  2) }, NULL },
			{ { 2302, 3988 }, { CALC_VORTEX (-17), CALC_VORTEX (  7) }, NULL },
			{ {  112, 9409 }, { CALC_VORTEX ( 10), CALC_VORTEX (  7) }, NULL },
			{ { 7752, 8906 }, { CALC_VORTEX ( 15), CALC_VORTEX ( 14) }, NULL },
			{ {  368, 6332 }, { CALC_VORTEX ( 22), CALC_VORTEX ( 16) }, NULL },
			{ { 9735, 3153 }, { CALC_VORTEX ( -6), CALC_VORTEX ( 19) }, NULL },
			{ { 5850, 6213 }, { CALC_VORTEX ( 10), CALC_VORTEX ( 20) }, NULL },
			{ {    0,    0 }, { ARILOU_HOME_X,     ARILOU_HOME_Y     }, NULL }
	};

// Reset the given starmap to the default static starmap array
void
DefaultStarmap (STAR_DESC *starmap)
{
	COUNT i;

	if (!starmap)
		return;

	for (i = 0; i < NUM_SOLAR_SYSTEMS + 1 + NUM_HYPER_VORTICES + 1 + 1; i++)
		starmap[i] = starmap_array[i];
}

// Seed the type of each star, randomly selecting a color and
// either dwarf or giant star (super giant is handled by plot).
// Default: 9 Super-giant, 24 giant, 469 dwarf 
// 53 white   85 blue   102 green   55 yellow 102 orange 105 red
// 47 w dwarf 80 b dwarf 96 g dwarf 50 y dwarf 97 o dwarf 99 r dwarf
//  5 w giant  4 b giant  4 g giant  2 y giant  5 o giant  4 r giant
//  1 w super  1 b super  2 g super  3 y super  0 o super  2 r super

#define NUM_DWARF 469 // Default number of dwarf stars
#define NUM_GIANT  24 // Default number of giant stars
#define NUM_SUPER   9 // Default number of super giant stars

void
SeedStarmap (STAR_DESC *starmap)
{
	COUNT i;

	if (!starmap)
		return;

	if (!StarGenRNG)
		StarGenRNG = RandomContext_New ();

	RandomContext_SeedRandom (StarGenRNG, optCustomSeed);

	for (i = 0; i < NUM_SOLAR_SYSTEMS; i++)
	{
		BYTE lo, hi;
		UWORD rand_val = RandomContext_Random (StarGenRNG);

		lo = LOBYTE (rand_val) % (NUM_DWARF + NUM_GIANT);
		lo = lo >= NUM_GIANT ? DWARF_STAR : GIANT_STAR;
		hi = HIBYTE (rand_val) % NUM_STAR_COLORS;

		starmap[i].Type = MAKE_STAR (lo, hi, -1);
		starmap[i].Index = 0;
	}
}

// Functions which know how a plotmap works call it "plot" so they can access
// these internal define functions.
#define PLOT_WEIGHT(plot, id) ((plot)[(id)].dist_sq[(id)])

static BOOLEAN
PlotValidStarPt (PLOT_LOCATION *plot, COUNT id)
{
	return (plot[id].star_pt.x != ~0) && (plot[id].star_pt.y != ~0);
}

static BOOLEAN
PlotHardcode (PLOT_LOCATION *plot, COUNT id)
{
	if (plot[id].star)
		return FALSE;

	return PlotValidStarPt (plot, id);
}

static BOOLEAN
PlotSet (PLOT_LOCATION *plot, COUNT id)
{
	if (!plot[id].star)
		return FALSE;

	return PlotValidStarPt (plot, id);
}

static DWORD
PlotMax (PLOT_LOCATION *plot, COUNT pi, COUNT pj)
{
	DWORD plot_max = 0;

	if (pi > pj)
		plot_max = plot[pi].dist_sq[pj];
	else
		plot_max = plot[pj].dist_sq[pi];

	return plot_max;
}

static DWORD
PlotMin (PLOT_LOCATION *plot, COUNT pi, COUNT pj)
{
	DWORD plot_min = 0;

	if (pi < pj)
		plot_min = plot[pi].dist_sq[pj];
	else
		plot_min = plot[pj].dist_sq[pi];

	return plot_min;
}

static void
PlotMaxSet (PLOT_LOCATION *plot, COUNT pi, COUNT pj, DWORD v)
{
	if (pi > pj)
		plot[pi].dist_sq[pj] = v;
	else
		plot[pj].dist_sq[pi] = v;
}

static void
PlotMinSet (PLOT_LOCATION *plot, COUNT pi, COUNT pj, DWORD v)
{
	if (pi < pj)
		plot[pi].dist_sq[pj] = v;
	else
		plot[pj].dist_sq[pi] = v;
}

// This is purely for debugging purposes - print out the plot name by ID
static void
print_plot_id (COUNT plot_id)
{
	static const char *const plot_name[] = {
			"ARILOU_DEFINED", "SOL_DEFINED", "SHOFIXTI_DEFINED",
			"MAIDENS_DEFINED", "START_COLONY_DEFINED", "SPATHI_DEFINED",
			"ZOQFOT_DEFINED", "MELNORME0_DEFINED", "MELNORME1_DEFINED",
			"MELNORME2_DEFINED", "MELNORME3_DEFINED", "MELNORME4_DEFINED",
			"MELNORME5_DEFINED", "MELNORME6_DEFINED", "MELNORME7_DEFINED",
			"MELNORME8_DEFINED", "TALKING_PET_DEFINED", "CHMMR_DEFINED",
			"SYREEN_DEFINED", "BURVIXESE_DEFINED", "SLYLANDRO_DEFINED",
			"DRUUGE_DEFINED", "BOMB_DEFINED", "AQUA_HELIX_DEFINED",
			"SUN_DEVICE_DEFINED", "TAALO_PROTECTOR_DEFINED",
			"SHIP_VAULT_DEFINED", "URQUAN_WRECK_DEFINED", "VUX_BEAST_DEFINED",
			"SAMATRA_DEFINED", "ZOQ_SCOUT_DEFINED", "MYCON_DEFINED",
			"EGG_CASE0_DEFINED", "EGG_CASE1_DEFINED", "EGG_CASE2_DEFINED",
			"PKUNK_DEFINED", "UTWIG_DEFINED", "SUPOX_DEFINED", "YEHAT_DEFINED",
			"VUX_DEFINED", "ORZ_DEFINED", "THRADD_DEFINED", "RAINBOW0_DEFINED",
			"RAINBOW1_DEFINED", "RAINBOW2_DEFINED", "RAINBOW3_DEFINED",
			"RAINBOW4_DEFINED", "RAINBOW5_DEFINED", "RAINBOW6_DEFINED",
			"RAINBOW7_DEFINED", "RAINBOW8_DEFINED", "RAINBOW9_DEFINED",
			"ILWRATH_DEFINED", "ANDROSYNTH_DEFINED", "MYCON_TRAP_DEFINED",
			"URQUAN0_DEFINED", "URQUAN1_DEFINED", "URQUAN2_DEFINED",
			"KOHRAH0_DEFINED", "KOHRAH1_DEFINED", "KOHRAH2_DEFINED",
			"DESTROYED_STARBASE_DEFINED", "MOTHER_ARK_DEFINED",
			"ZOQ_COLONY0_DEFINED", "ZOQ_COLONY1_DEFINED",
			"ZOQ_COLONY2_DEFINED", "ZOQ_COLONY3_DEFINED", "ALGOLITES_DEFINED",
			"SPATHI_MONUMENT_DEFINED", "EXCAVATION_SITE_DEFINED" };
	log_add (log_Debug, "%s (%d)", plot_name[plot_id], plot_id);
}

// The minimum distance you can set a max plot length to; needs to be
// non-zero, LARGER values have more weight.  The maximum distance you
// can set a min plot length to; too large and it will push off the map.
#define MIN_PLOT 100
#define MAX_PLOT 10000

// We effectively won't care about the weight of a max plot length above this
// value either, it caps
#define MAX_PWEIGHT 100000000 // (10000 * 10000) or MAX_PLOT * MAX_PLOT

// Sets the min and max distances (squared internally)
// of two plot IDs on given plotmap.  Also checks to see if already set,
// and remove the plot lengths from existing plotweights before changing.
// Also increments the plot weight totals of the plots.
// Min and max can't be the same value, must be at least 100 apart.
static void
SetPlotLength (PLOT_LOCATION *plot, COUNT plotA, COUNT plotB,
		COUNT p_min, COUNT p_max)
{
	COUNT min = p_min;
	COUNT max = p_max;

	// Reject bad data
	if (!plot || plotA >= NUM_PLOTS || plotB >= NUM_PLOTS ||
			p_min > p_max - 100)
	{
		log_add (log_Debug, "%s called with bad data (PTR %d %d %d %d)\n",
				"SetPlotLength (plotmap, plot, plot, min, max)",
				plotA, plotB, p_min, p_max);
		return;
	}

	// If you zero out max, it will treat it as MAX_PLOT (any length)
	// If your plot max/min is too small/large, push it up/down to the cap
	if ((max > MAX_PLOT) || (max == 0))
		max = MAX_PLOT;
	if (max < MIN_PLOT)
		max = MIN_PLOT;
	if (min > MAX_PLOT)
		min = MAX_PLOT;

	// If the plots already have a min or max, remove it from the plot_weight
	if (PlotMin (plot, plotA, plotB) > 0)
	{
#ifdef DEBUG_STARSEED_TRACE
		log_add (log_Debug, "SetPlotLength reducing plot min ");
		print_plot_id (plotA);
		log_add (log_Debug, " (weight %d) to ", PLOT_WEIGHT (plotA));
		print_plot_id (plotB);
		log_add (log_Debug, " (weight %d), min %d\n", PLOT_WEIGHT (plotB),
			(UWORD)sqrt (PlotMin (plotA, plotB)));
#endif
		PLOT_WEIGHT (plot, plotA) -=
				(UWORD)sqrt (PlotMin (plot, plotA, plotB));
		PLOT_WEIGHT (plot, plotB) -=
				(UWORD)sqrt (PlotMin (plot, plotA, plotB));
	}

	if (PlotMax (plot, plotA, plotB) != 0 &&
		PlotMax (plot, plotA, plotB) < MAX_PLOT * MAX_PLOT)
	{
#ifdef DEBUG_STARSEED_TRACE
		log_add (log_Debug, "SetPlotLength reducing plot max ");
		print_plot_id (plotA);
		log_add (log_Debug, " (weight %d) to ", PLOT_WEIGHT (plotA));
		print_plot_id (plotB);
		log_add (log_Debug, " (weight %d), max %d\n", PLOT_WEIGHT (plotB),
			MAX_PLOT - (UWORD)sqrt (PlotMax (plotA, plotB)));
#endif
		PLOT_WEIGHT (plot, plotA) +=
				(UWORD)sqrt (PlotMax (plot, plotA, plotB)) - MAX_PLOT;
		PLOT_WEIGHT (plot, plotB) +=
				(UWORD)sqrt (PlotMax (plot, plotA, plotB)) - MAX_PLOT;
	}

	// Now set the plot lengths
	PlotMinSet (plot, plotA, plotB, min * min);
	PlotMaxSet (plot, plotA, plotB, max * max);

	// Now we increase the weights
	PLOT_WEIGHT (plot, plotA) += min + MAX_PLOT - max;
	PLOT_WEIGHT (plot, plotB) += min + MAX_PLOT - max;
}

// If the min/max plot lengths are set and valid, gives relative weight of
// this plot pair, otherwise 0.  The relative weight is the min distance
// plus the (MAX_PLOT - the max distance) of each plot thread connected.
static DWORD
ConnectedPlot (PLOT_LOCATION *plot, COUNT plotA, COUNT plotB)
{
	DWORD pmin, pmax, wmin, wmax;

	if (!(plot && (plotA < NUM_PLOTS) && (plotB < NUM_PLOTS)))
	{
		log_add (log_Debug, "ConnectedPlot (plotmap, plot_id, plot_id) called "
				"with bad data PTR %d %d",
				plotA, plotB);
		return 0;
	}

	// Plot MIN (capped at max pweight) + MAX weight - PLOT MAX (if valid)
	pmin = PlotMin (plot, plotA, plotB);
	pmax = PlotMax (plot, plotA, plotB);
	wmin = (pmin > MAX_PWEIGHT) ? MAX_PWEIGHT : pmin;
	wmax = (pmax == 0 || pmax > MAX_PWEIGHT) ? 0 : MAX_PWEIGHT - pmax;

	return wmin + wmax;
}

// Used by GetNextPlot to re-iterate on a failed plot after pop-back.
// Needs SeedPlot to reset it as well (when it starts the clock).
static COUNT next_plot = ~0;

// Internal.
// This returns the plot_id (number) with the highest weight on the
// plot map which has yet to be assigned a home, or NUM_PLOTS if all
// plots are allocated For a plot to be set, both COORD and STAR_DESC
// ptr need data.  If both are set, we'll just stamp the starmap.
static COUNT
GetNextPlot (PLOT_LOCATION *plot)
{
	COUNT i;
	COUNT plot_id = 0;
	DWORD top_weight = 0;

	if (!plot)
	{
		log_add (log_Debug, "GetNextPlot (plotmap) called with bad data PTR");
		return 0;
	}

	// If we're already working on one, continue to try that one.
	if (next_plot < NUM_PLOTS && !PlotSet (plot, next_plot))
		return next_plot;

	// If we have hard coded plots still waiting to be placed, do one.
	for (i = 0; i < NUM_PLOTS; i++)
	{
		if (PlotHardcode (plot, i))
			return next_plot = i;
	}

	// Otherwise find the heaviest plot available.
	for (i = 0; i < NUM_PLOTS; i++)
	{
		if ((PLOT_WEIGHT (plot, i) > top_weight) && !(PlotSet (plot, i)))
		{
			plot_id = i;
			top_weight = PLOT_WEIGHT (plot, i);
		}
	}

	// After loop if top weight is 0 (plot_id will also be 0) there may be
	// unassigned plots without weight, find the first one:
	if (top_weight == 0)
	{
		while ((plot_id < NUM_PLOTS) && (PlotSet (plot, plot_id)))
			plot_id++;
	}

	// Now plot_id contains either the first unassigned plot with highest
	// weight, OR NUM_PLOTS
#ifdef DEBUG_STARSEED_TRACE_W
	log_add (log_Debug, "Top Weight %d Plot ID %d", top_weight, plot_id);
#endif
	return next_plot = plot_id;
}

// Internal but could be shared
// Sets all plot lengths and weights, locations and pointers to zero.
void
ResetPlot (PLOT_LOCATION *plot)
{
	COUNT i, j;

	if (!plot)
	{
		log_add (log_Debug, "ResetPlot (plotmap) called with bad data PTR.");
		return;
	}

	for (i = 0; i < NUM_PLOTS; i++)
	{
		for (j = 0; j < NUM_PLOTS; j++)
			plot[i].dist_sq[j] = 0;

		plot[i].star_pt = (POINT){ ~0, ~0 };
		plot[i].star = NULL;
	}
}

// Sets all plot locations to their position on the provided starmap.
void
DefaultPlot (PLOT_LOCATION *plot, STAR_DESC *starmap)
{
#define ARILOU_SPACE_X  438 // We don't seed arilou from the map, they
#define ARILOU_SPACE_Y 6372 // are hard code all the way.
	COUNT i;

	if (!plot || !starmap)
	{
		log_add (log_Debug, "DefaultPlot (plotmap, starmap) called "
				"with bad data PTR.");
		return;
	}

	ResetPlot (plot);

	plot[0].star_pt = (POINT){ ARILOU_SPACE_X, ARILOU_SPACE_Y };
	plot[0].star = &(starmap[NUM_SOLAR_SYSTEMS + 1 + NUM_HYPER_VORTICES + 1]);

	for (i = 0; i < NUM_SOLAR_SYSTEMS; i++)
	{
		if (starmap[i].Index > 0)
		{
			if (starmap[i].Index >= NUM_PLOTS)
				continue;

			plot[starmap[i].Index].star_pt = starmap[i].star_pt;
			plot[starmap[i].Index].star = &(starmap[i]);
		}
	}
}

// InitPlot will set the plotmap up with weighted connections to help
// the seeding engine determine correctness.
// Extended lore is taken into account regardless so that changing modes
// doesn't alter the seed.
void
InitPlot (PLOT_LOCATION *plotmap)
{
	COUNT i, j;

	if (!plotmap)
	{
		log_add (log_Debug, "InitPlot (plotmap) called with bad data PTR");
		return;
	}

	ResetPlot (plotmap);

	// Set up buffers around anyone with a zone of influence during the war
	// or after the war where homeworlds inside the zone wouldn't make sense
	// Orz are skipped, Androsynth takes care of them.
	COUNT home_map[23][2] =
	{
		{ ARILOU_DEFINED,       300 },
		{ SOL_DEFINED,          700 },
		{ YEHAT_DEFINED,        700 },
		{ SHOFIXTI_DEFINED,     700 },
		{ CHMMR_DEFINED,        700 },
		{ SYREEN_DEFINED,       700 },
		{ EGG_CASE0_DEFINED,    700 },
		{ MOTHER_ARK_DEFINED,   700 },

		{ DRUUGE_DEFINED,      1300 },
		{ PKUNK_DEFINED,        700 },
		{ UTWIG_DEFINED,        700 },
		{ SUPOX_DEFINED,        300 },
		{ ZOQFOT_DEFINED,       700 },
		{ BURVIXESE_DEFINED,    300 },
		{ START_COLONY_DEFINED, 300 },

		{ SAMATRA_DEFINED,     3000 },
		{ ANDROSYNTH_DEFINED,  1000 },
		{ ILWRATH_DEFINED,     1000 },
		{ MYCON_DEFINED,       1000 },
		{ SPATHI_DEFINED,      1000 },
		{ THRADD_DEFINED,      1000 },
		{ VUX_DEFINED,         1000 },
		{ TALKING_PET_DEFINED, 1000 }
	};

	// Total 8 + 7 + 8 currently 23 homeworlds
	// Set the homeworlds apart first (can be overwritten later)
	for (i = 0; i < 22; i++)
	{
		for (j = i + 1; j < 23; j++)
		{
			SetPlotLength (plotmap, home_map[i][0], home_map[j][0],
				(home_map[i][1] > home_map[j][1]) ?
				home_map[i][1] : home_map[j][1], MAX_PLOT);
		}
	}

	// Sets up Melnormes and Rainbow Worlds with minimal plot weight
	// also their connections to other races.
	InitMelnormeRainbow (plotmap);

	// The numbers next to a race are their strength.  The numbers at the start
	// of a comment are the standard distance in Prime seed between the plots.

	// Arilou 250 and Earthling, Slylandro
	// 6240 Keep humans far from the conflict at start
	// 1660 Vela is not too close to Sol, but limited by fuel
	// 5030 Arilou are not too close or far, so they can "hide" the humans
	// 5090 Arilou and Orz are not in the same *space*
	// 8480 The Slylandro are far away and annoying to find
	SetPlotLength (plotmap, SOL_DEFINED, SAMATRA_DEFINED, 5000, MAX_PLOT);
	SetPlotLength (plotmap, SOL_DEFINED, START_COLONY_DEFINED, 1500, 5000);
	SetPlotLength (plotmap, ARILOU_DEFINED, ORZ_DEFINED, 4000, MAX_PLOT);
	SetPlotLength (plotmap, ARILOU_DEFINED, SOL_DEFINED, 3000, 7000);
	SetPlotLength (plotmap, SLYLANDRO_DEFINED, SOL_DEFINED, 6000, MAX_PLOT);

	// Druuge 1400 and Melnorme
	// 2990 Burvix are outside Druuge space but close enough to lure
	// 650 Alas, the poor algolites.  Keep them in Druuge space for _reasons_
	// 6600 They're not very close to Spathi at all for some reason.
	SetPlotLength (plotmap, DRUUGE_DEFINED, BURVIXESE_DEFINED, 2000, 4000);
	SetPlotLength (plotmap, DRUUGE_DEFINED, ALGOLITES_DEFINED, 0, 1250);
	SetPlotLength (plotmap, SPATHI_DEFINED, ALGOLITES_DEFINED, 5000, MAX_PLOT);

	// Ilwrath 1410 and Chmrr, Chenjesu
	// 1490 The Chenjesu homeworld is between Ilwrath homeworld (guarding)
	// 1760 [Chenjesu] and the Pkunk howeworld
	// 3150 [Pkunk] Which the Ilwrath are attacking
	SetPlotLength (plotmap, CHMMR_DEFINED, ILWRATH_DEFINED, 1000, 3000);
	SetPlotLength (plotmap, CHMMR_DEFINED, PKUNK_DEFINED, 700, 3500);
	SetPlotLength (plotmap, ILWRATH_DEFINED, PKUNK_DEFINED, 3000, 6000);

	// Mycon 1070
	// 150 The Mycon start with the Sun Device very close
	// 510, 240, 520 The Egg Cases (Syra is Egg #0) are all very close as well
	// 1739 The trap should be outside Mycon SoI but not far
	SetPlotLength (plotmap, MYCON_DEFINED, SUN_DEVICE_DEFINED, 0, 500);
	SetPlotLength (plotmap, MYCON_DEFINED, EGG_CASE0_DEFINED, 300, 1250);
	SetPlotLength (plotmap, MYCON_DEFINED, EGG_CASE1_DEFINED, 0, 500);
	SetPlotLength (plotmap, MYCON_DEFINED, EGG_CASE2_DEFINED, 0, 800);
	SetPlotLength (plotmap, MYCON_DEFINED, MYCON_TRAP_DEFINED, 1200, 3500);

	// Orz 333 and Androsynth
	// Give Orz the standard UQ/KA push (they don't have other HW pushes)
	// 130 The Orz are very close / around to the Androsynth home
	// 80 The Orz are also around the Playground
	// 120 The Androsynth were near the Dig Site
	// 2150 The Androysnth fled Sol (but not too far because of colony)
	// 680 The Start Colony is near Androsynth space
	SetPlotLength (plotmap, ORZ_DEFINED, SAMATRA_DEFINED, 3000, MAX_PLOT);
	SetPlotLength (plotmap, ANDROSYNTH_DEFINED, ORZ_DEFINED, 0, 350);
	SetPlotLength (plotmap, ORZ_DEFINED, TAALO_PROTECTOR_DEFINED, 0, 350);
	SetPlotLength (plotmap,
			ANDROSYNTH_DEFINED, EXCAVATION_SITE_DEFINED, 0, 350);
	SetPlotLength (plotmap, ANDROSYNTH_DEFINED, SOL_DEFINED, 2000, 6000);
	SetPlotLength (plotmap,
			ANDROSYNTH_DEFINED, START_COLONY_DEFINED, 350, 1000);

	// Pkunk 666
	// 4410 The Pkunk went a pretty good distance from home
	SetPlotLength (plotmap, PKUNK_DEFINED, YEHAT_DEFINED, 3000, 6000);

	// Spathi 1000 and Mmrnmhrm (eventually)
	// 710 The Spathi were close to the contested world
	// 660 The Mmrnmhrm were close to the contested world
	// 1360 The Spathi and Mmrnmhrm were this far apart
	SetPlotLength (plotmap,
			SPATHI_DEFINED, SPATHI_MONUMENT_DEFINED, 300, 1000);
	SetPlotLength (plotmap,
			MOTHER_ARK_DEFINED, SPATHI_MONUMENT_DEFINED, 300, 1000);
	SetPlotLength (plotmap, MOTHER_ARK_DEFINED, SPATHI_DEFINED, 1000, 2000);

	// Supox 333
	// 1290 This is the Supox Utwig Super Friends Zone
	SetPlotLength (plotmap, SUPOX_DEFINED, UTWIG_DEFINED, 300, 3000);

	// Thraddash 833
	// 400 The Thraddash keep the Aqua Helix sacred
	// 6350 Thraddash are far from Chmmr for Ilwrath distraction
	// 5230 Have them start pretty far from Ilwrath space
	// 8090 And also have them start far from the Pkunk space 
	SetPlotLength (plotmap, THRADD_DEFINED,  AQUA_HELIX_DEFINED, 0, 700);
	SetPlotLength (plotmap, CHMMR_DEFINED,   THRADD_DEFINED,  3000, MAX_PLOT);
	SetPlotLength (plotmap, ILWRATH_DEFINED, THRADD_DEFINED,  3000, MAX_PLOT);
	SetPlotLength (plotmap, PKUNK_DEFINED,   THRADD_DEFINED,  3000, MAX_PLOT);

	// Umgah 833 (defined by their suffering: TALKING_PET_DEFINED)
	// Alas, no plot threads for them, just standard homeworld stuff

	// Ur Quan and Kohr Ah both 2666, and Syreen,
	// KA/UQ and use the SAMATRA_DEFINED as homeworld
	// The Ship Vault is in the battle zone
	// The UQ Wreck is outside the battle zone
	// 1820 The Ship Vault is specifically close to the Syreen
	SetPlotLength (plotmap, SAMATRA_DEFINED, SHIP_VAULT_DEFINED, 0, 3000);
	SetPlotLength (plotmap,
			SAMATRA_DEFINED, URQUAN_WRECK_DEFINED, 4000, MAX_PLOT);
	SetPlotLength (plotmap, SYREEN_DEFINED, SHIP_VAULT_DEFINED, 1700, 2100);
	// The UQ/KA bases are all in or near the battle zone
	SetPlotLength (plotmap, SAMATRA_DEFINED, URQUAN0_DEFINED, 0, 2500);
	SetPlotLength (plotmap, SAMATRA_DEFINED, URQUAN1_DEFINED, 0, 2500);
	SetPlotLength (plotmap, SAMATRA_DEFINED, URQUAN2_DEFINED, 0, 3000);
	SetPlotLength (plotmap, SAMATRA_DEFINED, KOHRAH0_DEFINED, 0, 2500);
	SetPlotLength (plotmap, SAMATRA_DEFINED, KOHRAH1_DEFINED, 0, 2500);
	SetPlotLength (plotmap, SAMATRA_DEFINED, KOHRAH2_DEFINED, 0, 3000);
	// This is an abandoned slave-shielded planet
	// (also used as random planet name by ZEX)
	SetPlotLength (plotmap,
			SAMATRA_DEFINED, DESTROYED_STARBASE_DEFINED, 3000, MAX_PLOT);

	// Utwig 666
	// 690 The Utwig keep their Bomb handy
	// 3070 The Burvixese were close enough to the Utwig to be targeted
	SetPlotLength (plotmap, UTWIG_DEFINED, BOMB_DEFINED,         0,  750);
	SetPlotLength (plotmap, UTWIG_DEFINED, BURVIXESE_DEFINED, 1000, 4000);

	// VUX 900
	// 320 Admiral ZEX (the maidens) is within VUX territory
	// 7950 the VUX beast is far away from ZEX
	SetPlotLength (plotmap, VUX_DEFINED, MAIDENS_DEFINED, 0, 1000);
	SetPlotLength
	(plotmap, VUX_BEAST_DEFINED, MAIDENS_DEFINED, 5000, MAX_PLOT);

	// Yehat 750 and Shofixti
	// 2020 The Shofixti and Yehat - brothers for life
	SetPlotLength (plotmap, SHOFIXTI_DEFINED, YEHAT_DEFINED, 700, 3000);

	// Zoq Fot 320
	// The ZFP start inside the conflict zone
	// 3850 Loosely bind the ZFP scout - ZFP homeworld
	// 720 and ZFP scout - SOL ; keep in mind Sol - Samatra > 5000
	// 200, 490, 580, 300 ZFP colonies are inside the war zone and
	// relatively near ZFP but not necessarily inside their zone
	SetPlotLength (plotmap, ZOQFOT_DEFINED,    SAMATRA_DEFINED,   1500, 2500);
	SetPlotLength (plotmap, ZOQFOT_DEFINED,    ZOQ_SCOUT_DEFINED, 2000, 5000);
	SetPlotLength (plotmap, ZOQ_SCOUT_DEFINED, SOL_DEFINED,          0, 1500);
	SetPlotLength (plotmap, ZOQFOT_DEFINED,    ZOQ_COLONY0_DEFINED,  0, 1250);
	SetPlotLength (plotmap, ZOQFOT_DEFINED,    ZOQ_COLONY1_DEFINED,  0, 1000);
	SetPlotLength (plotmap, ZOQFOT_DEFINED,    ZOQ_COLONY2_DEFINED,  0, 1000);
	SetPlotLength (plotmap, ZOQFOT_DEFINED,    ZOQ_COLONY3_DEFINED,  0,  750);
	SetPlotLength (plotmap, SAMATRA_DEFINED,   ZOQ_COLONY0_DEFINED,  0, 2500);
	SetPlotLength (plotmap, SAMATRA_DEFINED,   ZOQ_COLONY1_DEFINED,  0, 2500);
	SetPlotLength (plotmap, SAMATRA_DEFINED,   ZOQ_COLONY2_DEFINED,  0, 3000);
	SetPlotLength (plotmap, SAMATRA_DEFINED,   ZOQ_COLONY3_DEFINED,  0, 3000);
}

// Sets up the plot threads for rainbow worlds and Melnormes, including
// the Melnorme 1 near Sol, and Melnorme 7 near Thraddash
void
InitMelnormeRainbow (PLOT_LOCATION *plotmap)
{
	COUNT i, j;

	// Melnormes and Rainbow worlds all push each other pretty far away
	// to keep them scattered nicely. We then zero out their weights so
	// that they are picked last.  In practice 2500 (rainbow) and
	// 2800 (melnorme) are about as high as you can go before the
	// seeding algorithm slows way down.
	for (i = RAINBOW0_DEFINED; i <= RAINBOW9_DEFINED; i++)
	{
		plotmap[i].star = NULL;
		plotmap[i].star_pt = (POINT){ ~0, ~0 };

		for (j = RAINBOW0_DEFINED; j <= RAINBOW9_DEFINED; j++)
		{
			if (i != j)
				SetPlotLength (plotmap, i, j, 2500, MAX_PLOT);
		}
	}

	for (i = MELNORME0_DEFINED; i <= MELNORME8_DEFINED; i++)
	{
		plotmap[i].star = NULL;
		plotmap[i].star_pt = (POINT){ ~0, ~0 };

		for (j = MELNORME0_DEFINED; j <= MELNORME8_DEFINED; j++)
		{
			if (i != j)
				SetPlotLength (plotmap, i, j, 2750, MAX_PLOT);
		}
	}

	// Zero out their weights - just seeding them mostly last removes a
	// lot of the issues.
	for (i = RAINBOW0_DEFINED; i <= RAINBOW9_DEFINED; i++)
		plotmap[i].dist_sq[i] *= 0;
	for (i = MELNORME0_DEFINED; i <= MELNORME8_DEFINED; i++)
		plotmap[i].dist_sq[i] *= 0;

	// 670 Tanaka mentions a rainbow world, in Yehat space
	// 580 Thraddash mention a rainbow world,
	// 2350 Slylandro mention a rainbow world "not far"
	// 520 Supox mention a rainbow world "gross star color"
	// 500 By some strange coincidence, Melnormes have outpost #1 near SOL.
	// 160 Thraddash also have the stele on Melnorme #7
	SetPlotLength (plotmap, YEHAT_DEFINED,     RAINBOW0_DEFINED,    0, 1000);
	SetPlotLength (plotmap, THRADD_DEFINED,    RAINBOW5_DEFINED,    0, 1000);
	SetPlotLength (plotmap, SLYLANDRO_DEFINED, RAINBOW4_DEFINED, 1500, 3500);
	SetPlotLength (plotmap, SUPOX_DEFINED,     RAINBOW7_DEFINED,    0, 1000);
	SetPlotLength (plotmap, SOL_DEFINED,       MELNORME1_DEFINED,   0, 1000);
	SetPlotLength (plotmap, THRADD_DEFINED,    MELNORME7_DEFINED,   0, 1000);
}

// Internal
// Returns TRUE if all placed plots from plot_id's perspective ONLY are valid
// Don't need to worry about if stars are correct, as they may temporarily
// go past validation check but eventually if the star is in a bad spot,
// it will be replaced.  Although it may also impose irrelevant restrictions
// in the interim.  Do need to worry about undefined plot {~0,~0}.
static BOOLEAN
CheckValid (PLOT_LOCATION *plot, COUNT plot_id)
{
	COUNT i;

	if (!plot || plot_id >= NUM_PLOTS)
	{
		log_add (log_Debug, "CheckValid (plotmap, plot_id) called %d.\n"
			"with bad data or NULL: PTR", plot_id);
		return FALSE;
	}

	if (!PlotSet (plot, plot_id))
	{
		log_add (log_Debug, "CheckValid (plotmap, plot_id) called %d.\n"
			"with un-set plot:", plot_id);
		return FALSE;
	}

	for (i = 0; i < NUM_PLOTS; i++)
	{
		COORD dx, dy;
		DWORD sq_dist;
		DWORD pmin = PlotMin (plot, plot_id, i);
		DWORD pmax = PlotMax (plot, plot_id, i);

		if (i == plot_id)
			continue; // Don't check yourself

		if (!PlotSet (plot, i))
			continue;

		if (pmin == 0 && pmax == MAX_PWEIGHT)
			continue;

		dx = plot[plot_id].star_pt.x - plot[i].star_pt.x;
		dy = plot[plot_id].star_pt.y - plot[i].star_pt.y;

		sq_dist = (dx * dx) + (dy * dy);

#ifdef DEBUG_STARSEED_TRACE_X
		log_add (log_Debug, "__dsq %d mindsq %d maxdsq %d__", distance_sq,
			PlotMin (plot_id, i), PlotMax (plot_id, i));
#endif

		if (sq_dist < pmin || (sq_dist > pmax && pmax > 0))
			return FALSE;
	}
	return TRUE;
}

static BOOLEAN
NeedsHabitable (BYTE sIndex)
{
	switch (sIndex)
	{
	case SHOFIXTI_DEFINED:
	case START_COLONY_DEFINED:
	case ZOQFOT_DEFINED:
	case TALKING_PET_DEFINED:
	case SYREEN_DEFINED:
	case BURVIXESE_DEFINED:
	case DRUUGE_DEFINED:
	case SUN_DEVICE_DEFINED:
	case VUX_BEAST_DEFINED:
	case MYCON_DEFINED:
	case EGG_CASE0_DEFINED:
	case EGG_CASE1_DEFINED:
	case EGG_CASE2_DEFINED:
	case PKUNK_DEFINED:
	case UTWIG_DEFINED:
	case YEHAT_DEFINED:
	case VUX_DEFINED:
	case ORZ_DEFINED:
	case THRADD_DEFINED:
	case ANDROSYNTH_DEFINED:
	case MYCON_TRAP_DEFINED:
	case ZOQ_COLONY0_DEFINED:
	case ZOQ_COLONY1_DEFINED:
	case ZOQ_COLONY2_DEFINED:
	case ZOQ_COLONY3_DEFINED:
	case ALGOLITES_DEFINED:
		return TRUE;
	default:
		return FALSE;
	}
}

// Plotify (internal) takes
// starmap - map you are plotting
// star - star you are adjusting to the plot
// Using the provided starmap, set the passed star to proper plot
// specifications, using other plots on the starmap, and/or using
// the global starmap_array constants.
// We let the colors mostly stay random but this is easily changed.
void
Plotify (STAR_DESC *starmap, STAR_DESC *star)
{
	COUNT i = 0;
	BYTE star_size, star_color, star_owner, star_type;

	if (!starmap || !star)
	{
		log_add (log_Debug, "Plotify (starmap, star) called with NULL PTR.");
		return;
	}

	while (star->Index != starmap_array[i].Index)
	{
		if (++i >= NUM_SOLAR_SYSTEMS)
			return; // It doesn't have one
	}

	// Section 1: change the star to the right size for the plot
	star_size = STAR_TYPE (starmap_array[i].Type);
	star_color = STAR_COLOR (star->Type);
	star_owner = STAR_OWNER (star->Type);
	star->Type = MAKE_STAR (star_size, star_color, star_owner);

	// Section 2: change colors of stars based on plot
	// Specific homeworlds that work best with their correct color star (SOL)
	if (NeedsHabitable (star->Index))
	{
		DWORD rand_val = GetRandomSeedForStar (star);
		BYTE rand_color;

		star_type = STAR_TYPE (star->Type);
		star_color = STAR_COLOR (star->Type);
		star_owner = STAR_OWNER (star->Type);
		rand_color = star_color;

		if (star_type == DWARF_STAR && star_color == RED_BODY)
		{
			BYTE color_array[] = { BLUE_BODY, GREEN_BODY, ORANGE_BODY,
					WHITE_BODY, YELLOW_BODY };

			rand_color = color_array[rand_val % 5];
		}
		else if (star_type == GIANT_STAR
			&& (star_color == BLUE_BODY || star_color == GREEN_BODY
				|| star_color == WHITE_BODY))
		{
			BYTE color_array[] = { ORANGE_BODY, RED_BODY, YELLOW_BODY };

			rand_color = color_array[rand_val % 3];
		}

		if (rand_color != star_color)
			star->Type = MAKE_STAR (star_type, rand_color, star_owner);
	}

	if (star->Index == SOL_DEFINED)
		star->Type = starmap_array[i].Type;

	// On world 44s, the Eye Of Dogar is Green, of course
	// All other channels are false gods
	if (star->Index == ILWRATH_DEFINED)
	{
		COUNT newcolor = (STAR_COLOR (star->Type) + optCustomSeed) % 5;

		star_type = STAR_TYPE (star->Type);
		star_owner = STAR_OWNER (star->Type);
		star_color = newcolor >= GREEN_BODY ? newcolor + 1 : newcolor;

		if (optCustomSeed % 44 == 0 || optCustomSeed % 100 == 44)
			star->Type = starmap_array[i].Type;
		else
			star->Type = MAKE_STAR (star_type, star_color, star_owner);
	}

	// Green, Blue, and White giants are too hot for spathis.
	// This is an asthetic choice but a good one.
	if (star->Index == SPATHI_DEFINED)
	{
		star_type = STAR_TYPE (star->Type);
		star_owner = STAR_OWNER (star->Type);
		star_color = STAR_COLOR (star->Type);

		if (star_color == WHITE_BODY)
			star_color = YELLOW_BODY;
		if (star_color == BLUE_BODY)
			star_color = ORANGE_BODY;
		if (star_color == GREEN_BODY)
			star_color = RED_BODY;

		if (star_color != STAR_COLOR (star->Type))
			star->Type = MAKE_STAR (star_type, star_color, star_owner);
	}

	// Supox will NOT be the same color as rainbow world
	// This swaps yellow/blue, red/white, and green/orange
	if (star->Index == SUPOX_DEFINED)
	{
		BYTE star_temp;
		int j = 0;

		while (RAINBOW0_DEFINED != starmap[j].Index)
		{
			if (++j >= NUM_SOLAR_SYSTEMS)
				return; // It doesn't have one
		}

		star_owner = STAR_OWNER (star->Type);
		star_temp = STAR_COLOR (starmap[j].Type);

		// This will either increment or decriment based on even/odd
		// and then % 6 to put back into star_color.
		star_color = (star_temp + 6 + star_temp % 2 - (star_temp + 1) % 2) % 6;

		star->Type = MAKE_STAR (DWARF_STAR, star_color, star_owner);
	}

	// Rainbow worlds all get RAINBOW0's color, whatever it is.
	// We will use that later in the alien dialogs.
	if ((star->Index > RAINBOW0_DEFINED) && (star->Index <= RAINBOW9_DEFINED))
	{
		int j = 0;

		while (RAINBOW0_DEFINED != starmap[j].Index)
		{
			if (++j >= NUM_SOLAR_SYSTEMS)
				return; // It doesn't have one
		}

		star_type = STAR_TYPE (star->Type);
		star_owner = STAR_OWNER (star->Type);
		star_color = STAR_COLOR (starmap[j].Type);

		star->Type = MAKE_STAR (star_type, star_color, star_owner);
	}

	// Section 3: Mess with names of star systems
	// Melnormes live in super giants, and super giants take the Alpha
	// of their system.
	if ((star->Index >= MELNORME0_DEFINED) &&
		(star->Index <= MELNORME8_DEFINED) &&
		(star->Prefix > 1))
	{
		int j = 0;

		while ((starmap[j].Postfix != star->Postfix) ||
				(starmap[j].Prefix != 1))
		{
			if (++j >= NUM_SOLAR_SYSTEMS)
				return; // It doesn't have one
		}

#ifdef DEBUG_STARSEED
		log_add (log_Debug, "Melnorme %d swapping %d %d at %d.%d : %d.%d for "
			"%d %d at %d.%d : %d.%d",
			star->Index - MELNORME0_DEFINED, star->Prefix, star->Postfix,
			star->star_pt.x / 10, star->star_pt.x % 10,
			star->star_pt.y / 10, star->star_pt.y % 10,
			starmap[j].Prefix, starmap[j].Postfix,
			starmap[j].star_pt.x / 10, starmap[j].star_pt.x % 10,
			starmap[j].star_pt.y / 10, starmap[j].star_pt.y % 10);
#endif

		starmap[j].Prefix = star->Prefix;
		star->Prefix = 1;
	}

	// Humans and their egos.
	if (star->Index == SOL_DEFINED)
	{
		int j = 0;

		while (starmap[j].Postfix != 129) // Postfix 129 = "Sol"
		{
			if (++j >= NUM_SOLAR_SYSTEMS)
				return; // Somehow, Sol does not exist
		}

		if (star->Prefix == 0)
		{
			starmap[j].Postfix = star->Postfix;
			star->Postfix = 129;
		}
		else
		{
			int k, prefix = 0;

			// Re-order the stars to remove new Sol's prefix
			for (k = 0; k < NUM_SOLAR_SYSTEMS; k++)
			{
				if (starmap[k].Postfix == star->Postfix &&
					starmap[k].Prefix > star->Prefix)
				{
					starmap[k].Prefix--;
				}
			}

			// New Sol gets its name
			star->Prefix = 0;
			star->Postfix = 129;

			// Find the nearest constellation to old Sol
			STAR_DESC *pStr = FindNearestConstellation (starmap,
				starmap[j].star_pt);

			// Find the highest Prefix
			for (k = 0; k < NUM_SOLAR_SYSTEMS; k++)
			{
				if (starmap[k].Postfix == pStr->Postfix &&
					starmap[k].Prefix > prefix)
				{
					prefix = starmap[k].Prefix;
				}
			}

			// Old Sol gets new Prefix/Postfix.  It shouldn't be possible,
			// but just in case, cap Prefix at 14 ("Xi")
			starmap[j].Postfix = pStr->Postfix;
			starmap[j].Prefix = (prefix >= 14 ? 14 : prefix + 1);

			// Old Sol JUST MIGHT be a Melnorme, in which case
			Plotify (starmap, &starmap[j]);
		}
	}

	// Alas, the poor algolites... wherever they are, the stars
	// carry their name (Postfix 113 = "Algol").
	if (star->Index == ALGOLITES_DEFINED)
	{
		int j = 0;

		for (j = 0; j < NUM_SOLAR_SYSTEMS; j++)
		{
			if (&starmap[j] == star)
				continue; // Not yet...

			if (starmap[j].Postfix == star->Postfix)
				starmap[j].Postfix = 113;
			else if (starmap[j].Postfix == 113)
				starmap[j].Postfix = star->Postfix;
		}

		star->Postfix = 113;
	}
}

#ifdef DEBUG_STARSEED_TRACE
COUNT last_err = NUM_PLOTS;
void
DebugPlotTicker (COUNT plot_id)
{
	if (last_err == plot_id)
	{
		log_add (log_Debug, ".");
	}
	else
	{
		log_add (log_Debug, "\n");
		print_plot_id (plot_id);
		last_err = plot_id;
	}
}
#endif

// The amount we skip around in the starmap, must be coprime with
// NUM_SOLAR_SYSTEMS (502)
#define STAR_FACTOR 89

// SeedPlot will create a seeded location for each remaining item on the
// plotmap which does not have an assigned location, within the bounds
// provided by the min/max range variables.  If a valid location can be found,
// recurse further until complete, otherwise return failed plot ID which is
// used by previous iteration to retry with differnt locations.
// NUM_PLOTS = success; NUM_PLOTS + 1 = timed out
COUNT
SeedPlot (PLOT_LOCATION *plotmap, STAR_DESC *starmap)
{
	UWORD rand_val;
	COUNT i, plot_id, star_id;
	COUNT return_id, timelimit;
	static clock_t timer;
	BOOLEAN my_clock = FALSE;
	static BOOLEAN timer_running = FALSE;

	if (!plotmap || !starmap)
	{
		log_add (log_Debug, "SeedPlot (plotmap, starmap) called with NULL PTR.");
		return 0;
	}

	// The clock.  The first time this is called the clock is not running.
	// It will start the clock, and set timer_running TRUE globally, and
	// my_clock TRUE *locally*, which is how you detect the top layer of the
	// recursion and thus stop the clock on failure.

#ifdef DEBUG_STARSEED_TRACE_Z
	BOOLEAN tried[NUM_SOLAR_SYSTEMS] = { FALSE };
	//BOOLEAN tried[NUM_SOLAR_SYSTEMS] = {[0 ... NUM_SOLAR_SYSTEMS - 1] = FALSE};
	for (i = 0; i < NUM_SOLAR_SYSTEMS; i++)
		tried[i] = 0;
#endif

	// timelimit is in deciseconds, if loading 60 seconds, if new 2 seconds
	timelimit = (GLOBAL (CurrentActivity) ? 600 : 20);

#ifdef DEBUG_STARSEED_TRACE
	timelimit = (GLOBAL (CurrentActivity) ? 3600 : 3600);
#endif

	if (!StarGenRNG)
		StarGenRNG = RandomContext_New ();

	if (!timer_running)
	{
#ifdef DEBUG_STARSEED
		log_add (log_Debug, "Starting a timer; global activity %d | "
			"optCustomSeed %d | NUM_PLOTS %d.", GLOBAL (CurrentActivity),
			optCustomSeed, NUM_PLOTS);
#endif

		// Basically a wrapper around the recursion.
		timer_running = TRUE;
		next_plot = ~0;
		my_clock = TRUE;
		timer = clock ();
		RandomContext_SeedRandom (StarGenRNG, optCustomSeed);

		// NULL out all the plot pointers so that it "places" pregens
		// in order to properly Plotify () the pregens.  ARILOU don't need.
		for (i = 1; i < NUM_PLOTS; i++)
			plotmap[i].star = NULL;

		// Just in case hard coded ARILOU doesn't have a pointer
		// use Arilou homeworld pointer so we can just skip it
		if (PointSet (plotmap[ARILOU_DEFINED].star_pt))
		{
			plotmap[ARILOU_DEFINED].star =
					&(starmap[NUM_SOLAR_SYSTEMS + 1 + NUM_HYPER_VORTICES + 1]);
		}
	}
	else if ((clock () - timer) / 100000 > timelimit)
	{
		log_add (log_Debug, "TIME'S UP!  Giving up on seed %d.", optCustomSeed);
		timer_running = FALSE;
		return NUM_PLOTS + 1;
	}

	rand_val = RandomContext_Random (StarGenRNG);

	// choose a plot by weight
	if ((plot_id = GetNextPlot (plotmap)) == NUM_PLOTS)
	{
		// Sanity check the placements - they all pass PlotSet(plot, id)
		// but may be missing from starmap.
		//
		// All plots are assigned, but any without location allocated
		// were passed in and need Plotify().
		//next_plot = ~0;
		timer_running = FALSE;

		for (i = 1; i < NUM_PLOTS; i++)
		{
			if (!plotmap[i].star ||
				plotmap[i].star != FindNearestStar (starmap, plotmap[i].star_pt))
			{
				print_plot_id (i);

				log_add (log_Debug, " star ptr was unassigned, corrected.");

				plotmap[i].star = FindNearestStar (starmap, plotmap[i].star_pt);
			}
			if ((plotmap[i].star_pt.x != plotmap[i].star->star_pt.x) ||
				(plotmap[i].star_pt.y != plotmap[i].star->star_pt.y))
			{
				print_plot_id (i);

				log_add (log_Debug, " coords don't match star ptr, corrected.");

				plotmap[i].star_pt = plotmap[i].star->star_pt;
			}
			if (plotmap[i].star->Index > 0 && plotmap[i].star->Index != i)
			{
				print_plot_id (i);

				log_add (log_Debug, " plot wants to be at star %05.1f : %05.1f "
						"but plot ID ", (float)plotmap[i].star_pt.x / 10,
						(float)plotmap[i].star_pt.y / 10);

				print_plot_id (plotmap[i].star->Index);

				log_add (log_Debug, " is there, ABORT!!!!");

				return i;
			}
			if (plotmap[i].star->Index != i)
			{
				print_plot_id (i);

				log_add (log_Debug, " plot location was missing from star, "
						"corrected.");

				plotmap[i].star->Index = i;
				Plotify (starmap, plotmap[i].star);
			}
		}

#ifdef DEBUG_STARSEED
		for (i = 1; i < NUM_PLOTS; i++)
		{
			print_plot_id (i);
			log_add (log_Debug, " at %05.1f : %05.1f.\n",
				(float)plotmap[i].star_pt.x / 10,
				(float)plotmap[i].star_pt.y / 10);
		}
#endif

		return NUM_PLOTS;
	}

#ifdef DEBUG_STARSEED_TRACE
	log_add (log_Debug, "\nSelected ");
	print_plot_id (plot_id);
#endif

	// Coordinates and no pointer means seed a static value (first)
	// We do it this way so we can Plotify at the end
	if (plotmap[plot_id].star_pt.x != ~0 && plotmap[plot_id].star_pt.y != ~0)
	{
		plotmap[plot_id].star =
				FindNearestStar (starmap, plotmap[plot_id].star_pt);

#ifdef DEBUG_STARSEED
#ifndef DEBUG_STARSEED_TRACE
		log_add (log_Debug, "Selected ");
		print_plot_id (plot_id);
#endif
		log_add (log_Debug, " placing in pre-generated location "
			"%05.1f : %05.1f (given %05.1f : %05.1f)\n",
			(float)plotmap[plot_id].star->star_pt.x / 10,
			(float)plotmap[plot_id].star->star_pt.y / 10,
			(float)plotmap[plot_id].star_pt.x / 10,
			(float)plotmap[plot_id].star_pt.y / 10);
#endif

		if (plotmap[plot_id].star->Index &&
			plotmap[plot_id].star->Index != plot_id)
		{
			print_plot_id (plot_id);
			log_add (log_Debug, " cannot be placed in location "
					"%05.1f : %05.1f due to existing plot ",
					(float)plotmap[plot_id].star->star_pt.x / 10,
					(float)plotmap[plot_id].star->star_pt.y / 10);
			print_plot_id (plotmap[plot_id].star->Index);
			log_add (log_Debug, ", aborting...\n");
			return plot_id;
		}

		plotmap[plot_id].star_pt = plotmap[plot_id].star->star_pt;
		plotmap[plot_id].star->Index = plot_id;

		return_id = SeedPlot (plotmap, starmap);

		if (return_id == NUM_PLOTS)
		{
			timer_running = FALSE;
			Plotify (starmap, plotmap[plot_id].star);
			return return_id;
		}

		// Either we ran out of time or downstream seeding failed, pop layer
		plotmap[plot_id].star->Index = 0;
		plotmap[plot_id].star = NULL;

		if (my_clock)
		{
			log_add (log_Debug, "Complete failure, stopping clock.\n");
			timer_running = FALSE;
		}

		return return_id;
	}
	// Otherwise find this plot an empty star to call home, then recurse
	for (i = 0; i < NUM_SOLAR_SYSTEMS; i++)
	{
#ifdef DEBUG_STARSEED_TRACE
		DebugPlotTicker (plot_id);
#endif
		// ARILOU is a special case, we pick a point not a star
		if (plot_id == ARILOU_DEFINED)
		{
			POINT ari_pt;

			star_id = (rand_val + i * STAR_FACTOR) % 100;

			ari_pt.x = (star_id / 10) * 1000 + LOBYTE (rand_val) * 100 / 256;
			ari_pt.y = (star_id % 10) * 1000 + HIBYTE (rand_val) * 100 / 256;
			plotmap[ARILOU_DEFINED].star_pt = ari_pt;

			plotmap[ARILOU_DEFINED].star =
					FindNearestStar (starmap, plotmap[ARILOU_DEFINED].star_pt);

			// Anything less than 2.0 units from a star is too close
			if (plotmap[ARILOU_DEFINED].star)
			{
				COORD dx = ari_pt.x - plotmap[ARILOU_DEFINED].star->star_pt.x;
				COORD dy = ari_pt.y - plotmap[ARILOU_DEFINED].star->star_pt.y;
				DWORD sq_dist = (dx * dx) + (dy * dy);

				if (sq_dist < 400)
					continue;
			}

			// Arilou homeworld pointer for reasons
			star_id = NUM_SOLAR_SYSTEMS + 1 + NUM_HYPER_VORTICES + 1;
			plotmap[plot_id].star = &(starmap[star_id]);
		}
		else
		{
			star_id = (rand_val + i * STAR_FACTOR) % NUM_SOLAR_SYSTEMS;

			// Not empty, requeue
			if (starmap[star_id].Index != 0)
				continue;

			// Put the plot in the starsystem
			starmap[star_id].Index = plot_id;

			// Put the starsystem in the plot
			plotmap[plot_id].star_pt = starmap[star_id].star_pt;
			plotmap[plot_id].star = &(starmap[star_id]);
		}

		// If this is valid, then try and move on to the next plot.
		// If recursion succeeds, success.  Otherwise, if unrelated to us,
		// pop this layer entirely, or if is related to us, requeue this.
		// This is not 100% mathematically complete; if the cause of failure
		// is because the star I selected made it no longer possible for the
		// other plots to complete.  Additionally, it should attempt to
		// repick the failed plot, altering the seeding tree going forward
		// and losing significant areas of the solution set.  This is
		// preferable to a high failure %.
		if (CheckValid (plotmap, plot_id))
		{
#ifdef DEBUG_STARSEED_TRACE
			print_plot_id (plot_id);
			log_add (log_Debug, " trying %05.1f : %05.1f ",
				(float)plotmap[plot_id].star_pt.x / 10,
				(float)plotmap[plot_id].star_pt.y / 10);
#endif

			return_id = SeedPlot (plotmap, starmap);
			if (return_id == NUM_PLOTS)
			{
				timer_running = FALSE;

				if (plot_id != ARILOU_DEFINED)
					Plotify (starmap, plotmap[plot_id].star);

				return return_id;
			}

			// If we ran out of time or the plot is not heavily connected,
			// pop this layer
			if (return_id > NUM_PLOTS ||
					ConnectedPlot (plotmap, plot_id, return_id) <= 2000000)
			{
#ifdef DEBUG_STARSEED_TRACE_Y
				log_add (log_Debug, " [%d] Popping ", return_id);
				print_plot_id (plot_id);
				log_add (log_Debug, ", from %05.1f : %05.1f [C %d]",
						(float)plotmap[plot_id].star_pt.x / 10,
						(float)plotmap[plot_id].star_pt.y / 10,
						(return_id > NUM_PLOTS) ? -1 :
						(DWORD)sqrt (ConnectedPlot
						(plotmap, plot_id, return_id)));
#endif
				if (plot_id != ARILOU_DEFINED)
					starmap[star_id].Index = 0;

				plotmap[plot_id].star_pt = (POINT){ ~0, ~0 };
				plotmap[plot_id].star = NULL;

				if (my_clock)
				{
					log_add (log_Debug, "Complete failure, stopping clock.");
					timer_running = FALSE;
				}

				return return_id;
			}
		}

		// admit defeat and move on to the next star system
#ifdef DEBUG_STARSEED_TRACE_Y
		log_add (log_Debug, "Removing ");
		print_plot_id (plot_id);
		log_add (log_Debug, ", from %05.1f : %05.1f, ",
			(float)plotmap[plot_id].star_pt.x / 10,
			(float)plotmap[plot_id].star_pt.y / 10);
#endif

		if (plot_id != ARILOU_DEFINED)
			starmap[star_id].Index = 0;

		plotmap[plot_id].star_pt = (POINT){ ~0, ~0 };
		plotmap[plot_id].star = NULL;
	}

#ifdef DEBUG_STARSEED_TRACE_Z
	log_add (log_Debug, "RAN OUT OF PERMUTATIONS.");
#endif

	// Ran out of stars to try - this particular branch is impossible 
	// return my own plot ID to pop above
	if (my_clock)
	{
		log_add (log_Debug, "Complete failure, stopping clock.");
		timer_running = FALSE;
	}

	return (plot_id);
}

// Reset the quasispace portal map to the static default portalmap_array
void
DefaultQuasispace (PORTAL_LOCATION *portalmap)
{
	COUNT i;

	if (!portalmap)
		return;

	for (i = 0; i < NUM_HYPER_VORTICES + 1; i++)
	{
		portalmap[i].star_pt = portalmap_array[i].star_pt;
		portalmap[i].quasi_pt = portalmap_array[i].quasi_pt;
		portalmap[i].nearest_star = FindNearestConstellation

		((void *)starmap_array, portalmap[i].star_pt);

		if (!portalmap[i].nearest_star)
		{
			log_add (log_Debug, "BAD Quasi Portal %c at %05.1f : %05.1f, %s",
				'A' + i, (float)portalmap[i].star_pt.x / 10,
				(float)portalmap[i].star_pt.y / 10,
				"but no star found with FindNearestStar.\n");
		}
	}
}

// Seeds the quasispace to hyperspace portals in hyperspace, ensuring a minimum
// distance between each.  Then randomizes the quasispace vortices using a
// random 0..25 * VORTEX_SCALE (similar to how they appear to be created),
// and keep them a minimum distance apart as well.
// Then sort the quasi side based on Y value ascending (starmap requirement)
// Then shove the coords into the star_map (QUASI side) in the same order
BOOLEAN
SeedQuasispace (PORTAL_LOCATION *portalmap, PLOT_LOCATION *plotmap,
	STAR_DESC *starmap)
{
	PORTAL_LOCATION swap;
	UWORD rand_val;
	COUNT i, j;
	BOOLEAN valid;

	if (!portalmap || !plotmap || !starmap)
	{
		log_add (log_Debug, "Seed Quasispace called with NULL pointer(s).");
		return FALSE;
	}

	if (!StarGenRNG)
	{
		log_add (log_Debug, "****SeedQuasispace creating a STAR GEN RNG****\n");
		StarGenRNG = RandomContext_New ();
	}

	RandomContext_SeedRandom (StarGenRNG, optCustomSeed);

	// NUM_HYPER_VORTICES is the Arilou Homeworld, but no reason to move it
	for (i = 0; i < NUM_HYPER_VORTICES; i++)
	{
		do
		{
			valid = TRUE;
			// Place a portal near, but not too near, SOL first.
			if (i == 0)
			{
				rand_val = RandomContext_Random (StarGenRNG);
				// I know this seems arbitrary but rand(256) * 9 gives a value
				// between 0 and 2295.  Half of that is below 1147, the other
				// half above.
				// We locate the portal by up to 1147 (114.7) in any direction.
				// Also note COORD is just SWORD and can be negative.
				portalmap[i].star_pt = (POINT){
						(COORD)LOBYTE (rand_val) * 9 +
						plotmap[SOL_DEFINED].star_pt.x - 1147,
						(COORD)HIBYTE (rand_val) * 9 +
						plotmap[SOL_DEFINED].star_pt.y - 1147 };
				// Take care of anything off the map (w/in 18.9) or too close
				// to SOL.  Here, 250000 (50.0 squared) is the min distance
				// squared from SOL to portal and 1000000 (100.0 squared) is
				// the max distance squared from SOL to portal.
				// Note: as long as MIN_PORTAL > 1000 + 500 (1500) you don't
				// have to check for other portals too close to SOL
				// (as long as 500 is that limit).
				if ((portalmap[i].star_pt.x < 189) ||
					(portalmap[i].star_pt.x > MAX_X_UNIVERSE - 189) ||
					(portalmap[i].star_pt.y < 189) ||
					(portalmap[i].star_pt.y > MAX_Y_UNIVERSE - 189) ||
					((portalmap[i].star_pt.x -
						plotmap[SOL_DEFINED].star_pt.x) *
						(portalmap[i].star_pt.x -
							plotmap[SOL_DEFINED].star_pt.x) +
						(portalmap[i].star_pt.y -
							plotmap[SOL_DEFINED].star_pt.y) *
						(portalmap[i].star_pt.y -
							plotmap[SOL_DEFINED].star_pt.y) < 250000) ||
					((portalmap[i].star_pt.x -
						plotmap[SOL_DEFINED].star_pt.x) *
						(portalmap[i].star_pt.x -
							plotmap[SOL_DEFINED].star_pt.x) +
						(portalmap[i].star_pt.y -
							plotmap[SOL_DEFINED].star_pt.y) *
						(portalmap[i].star_pt.y -
							plotmap[SOL_DEFINED].star_pt.y) > 1000000))
				{
					valid = FALSE;
					continue;
				}
			}
			else
			{	// Place a portal, make sure it is MIN_PORTAL from the others
				rand_val = RandomContext_Random (StarGenRNG);
				// Squeeze gently at the sides to prevent being close to
				// map edges.  This should give a value between
				// 189 [0] and 9810 [255].
				// ([rnd] 255 * 9999 / 265 = 9621) + 189 = 9810
				// (or 189 below the top)
				portalmap[i].star_pt = (POINT){ LOBYTE (rand_val) *
						MAX_X_UNIVERSE / 265 + 189,
						HIBYTE (rand_val) * MAX_Y_UNIVERSE / 265 + 189 };
				for (j = 0; j < i; j++)
				{
					if ((portalmap[i].star_pt.x - portalmap[j].star_pt.x) *
						(portalmap[i].star_pt.x - portalmap[j].star_pt.x) +
						(portalmap[i].star_pt.y - portalmap[j].star_pt.y) *
						(portalmap[i].star_pt.y - portalmap[j].star_pt.y) <
						MIN_PORTAL * MIN_PORTAL)
					{
						valid = FALSE;
					}
				}
				if (!valid)
					continue;
			}

			if (portalmap[i].star_pt.x <= 0 ||
				portalmap[i].star_pt.x >= MAX_X_UNIVERSE ||
				portalmap[i].star_pt.y <= 0 ||
				portalmap[i].star_pt.y >= MAX_Y_UNIVERSE)
			{
				log_add (log_Debug, "BAD Quasi Portal %c at %05.1f : %05.1f, %s",
					'A' + i, (float)portalmap[i].star_pt.x / 10,
					(float)portalmap[i].star_pt.y / 10,
					"but no star found with FindNearestStar.\n");
				valid = FALSE;
				continue;
			}

			// Find the nearest constellation name to assign to this portal
			portalmap[i].nearest_star = FindNearestConstellation
			(star_array, portalmap[i].star_pt);
			if (!portalmap[i].nearest_star)
			{
				log_add (log_Debug, "BAD Quasi Portal %c at %05.1f : %05.1f, %s",
					'A' + i, (float)portalmap[i].star_pt.x / 10,
					(float)portalmap[i].star_pt.y / 10,
					"but no star found with FindNearestStar.\n");
				valid = FALSE;
				continue;
			}

			if ((portalmap[i].nearest_star->star_pt.x -
				portalmap[i].star_pt.x) *
				(portalmap[i].nearest_star->star_pt.x -
					portalmap[i].star_pt.x) +
				(portalmap[i].nearest_star->star_pt.y -
					portalmap[i].star_pt.y) *
				(portalmap[i].nearest_star->star_pt.y -
					portalmap[i].star_pt.y) < 400)
			{
#ifdef DEBUG_STARSEED
				log_add (log_Debug, "Picked Quasi Portal %c at %05.1f : %05.1f, ",
					'A' + i, (float)portalmap[i].star_pt.x / 10,
					(float)portalmap[i].star_pt.y / 10);
				log_add (log_Debug, "nearest star found at %05.1f : %05.1f, ",
					(float)portalmap[i].nearest_star->star_pt.x / 10,
					(float)portalmap[i].nearest_star->star_pt.y / 10);
				log_add (log_Debug, "portal TOO CLOSE to star.\n");
#endif
				valid = FALSE;
				continue;
			}
		} while (!valid);

		valid = FALSE;

		// Now we give a random vortex scaled position,
		// keeping specific distances in mind.
		while (!valid)
		{
			valid = TRUE;
			rand_val = RandomContext_Random (StarGenRNG);
			portalmap[i].quasi_pt = (POINT)
			{ (LOBYTE (rand_val) * 51 / 256 - 25) * VORTEX_SCALE + 5000,
			(HIBYTE (rand_val) * 51 / 256 - 25) * VORTEX_SCALE + 5000 };
			for (j = 0; j < i; j++)
			{
				if ((portalmap[i].quasi_pt.x - portalmap[j].quasi_pt.x) *
					(portalmap[i].quasi_pt.x - portalmap[j].quasi_pt.x) +
					(portalmap[i].quasi_pt.y - portalmap[j].quasi_pt.y) *
					(portalmap[i].quasi_pt.y - portalmap[j].quasi_pt.y) <
					MIN_VORTEX * MIN_VORTEX)
				{
					valid = FALSE;
				}
			}
			if ((portalmap[i].quasi_pt.x - 5000) *
				(portalmap[i].quasi_pt.x - 5000) +
				(portalmap[i].quasi_pt.y - 5000) *
				(portalmap[i].quasi_pt.y - 5000) <
				MIN_VORTEX * MIN_VORTEX)
			{
				valid = FALSE;
			}
		}
	}

	// Now we must sort the quasi side and place in the starmap
	valid = FALSE;
	while (!valid)
	{
		valid = TRUE;

		for (i = 0; i < NUM_HYPER_VORTICES - 1; i++)
		{
			for (j = i + 1; j < NUM_HYPER_VORTICES; j++)
			{
				if (portalmap[i].quasi_pt.y > portalmap[j].quasi_pt.y ||
					(portalmap[i].quasi_pt.y == portalmap[j].quasi_pt.y &&
						portalmap[i].quasi_pt.x > portalmap[j].quasi_pt.x))
				{
					valid = FALSE;
					swap = portalmap[i];
					portalmap[i] = portalmap[j];
					portalmap[j] = swap;
				}
			}
		}
	}

	for (i = 0, j = NUM_SOLAR_SYSTEMS + 1; i < NUM_HYPER_VORTICES; ++i, ++j)
	{
		starmap[j].star_pt = portalmap[i].quasi_pt;
	}

	return TRUE;
}

typedef struct
{
	const char *idStr;
	COUNT id;
} PlotIdMap;

// The PlotIdMap is sorted **by name** for the binary search function.
static PlotIdMap plotIdMap[] =
{
	{ "algolites",          ALGOLITES_DEFINED          }, // Algol [IV]
	{ "androsynth",         ANDROSYNTH_DEFINED         }, // Eta Vulpeculae
	{ "aqua helix",         AQUA_HELIX_DEFINED         }, // Zeta Draconis
	{ "arilou",             ARILOU_DEFINED             }, // 43.8 : 637.2
	{ "bomb",               BOMB_DEFINED               }, // Zeta Hyades [VI-B]
	{ "burvixese",          BURVIXESE_DEFINED          }, // Arcturus [I]
	{ "chmmr",              CHMMR_DEFINED              }, // Procyon
	{ "destroyed starbase", DESTROYED_STARBASE_DEFINED },
	{ "druuge",             DRUUGE_DEFINED             }, // Zeta Persei [I]
	{ "egg case 0",         EGG_CASE0_DEFINED          }, // Beta Copernicus [I]
	{ "egg case 1",         EGG_CASE1_DEFINED          },
	{ "egg case 2",         EGG_CASE2_DEFINED          },
	{ "excavation site",    EXCAVATION_SITE_DEFINED    }, // ALPHA LALANDE I
	{ "ilwrath",            ILWRATH_DEFINED            }, // .. / .. / 022.9, 366.6
	{ "kohrah 0",           KOHRAH0_DEFINED            },
	{ "kohrah 1",           KOHRAH1_DEFINED            },
	{ "kohrah 2",           KOHRAH2_DEFINED            },
	{ "maidens",            MAIDENS_DEFINED            }, // Alpha Cerenkov [I]
	{ "melnorme 0",         MELNORME0_DEFINED          },
	{ "melnorme 1",         MELNORME1_DEFINED          }, // Alpha Centauri (SOL)
	{ "melnorme 2",         MELNORME2_DEFINED          },
	{ "melnorme 3",         MELNORME3_DEFINED          },
	{ "melnorme 4",         MELNORME4_DEFINED          },
	{ "melnorme 5",         MELNORME5_DEFINED          },
	{ "melnorme 6",         MELNORME6_DEFINED          },
	{ "melnorme 7",         MELNORME7_DEFINED          }, // Alpha Apodis (Thraddash)
	{ "melnorme 8",         MELNORME8_DEFINED          },
	{ "mother ark",         MOTHER_ARK_DEFINED         }, // Delta Virginis (not said)
	{ "mycon",              MYCON_DEFINED              }, // Brahe / 629.1, 220.8
	{ "mycon trap",         MYCON_TRAP_DEFINED         }, // Organon [1] [I]
	{ "orz",                ORZ_DEFINED                }, // Gamma Vulpeculae
	{ "pkunk",              PKUNK_DEFINED              }, // Gamma Krueger [I]
	{ "rainbow 0",          RAINBOW0_DEFINED           }, // Zeta Sextantis (Yehat)
	{ "rainbow 1",          RAINBOW1_DEFINED           }, //
	{ "rainbow 2",          RAINBOW2_DEFINED           }, //
	{ "rainbow 3",          RAINBOW3_DEFINED           }, //
	{ "rainbow 4",          RAINBOW4_DEFINED           }, // Slylandro (blue pair)
	{ "rainbow 5",          RAINBOW5_DEFINED           }, // Epsilon Draconis (Thradd)
	{ "rainbow 6",          RAINBOW6_DEFINED           },
	{ "rainbow 7",          RAINBOW7_DEFINED           }, // Beta Leporis (Supox)
	{ "rainbow 8",          RAINBOW8_DEFINED           },
	{ "rainbow 9",          RAINBOW9_DEFINED           }, // GIANT rbw (Groombridge)
	{ "samatra",            SAMATRA_DEFINED            }, // Delta Crateris
	{ "ship vault",         SHIP_VAULT_DEFINED         }, // Epsilon Camelopardalis
	{ "shofixti",           SHOFIXTI_DEFINED           }, // Delta Gorno
	{ "slylandro",          SLYLANDRO_DEFINED          }, // Beta Corvi
	{ "sol",                SOL_DEFINED                },
	{ "spathi",             SPATHI_DEFINED             }, // Epsilon Gruis
	{ "spathi monument",    SPATHI_MONUMENT_DEFINED    }, // Beta Herculis
	{ "start colony",       START_COLONY_DEFINED       }, // Vela
	{ "sun device",         SUN_DEVICE_DEFINED         }, // Beta Brahe
	{ "supox",              SUPOX_DEFINED              },
	{ "syreen",             SYREEN_DEFINED             }, // Betelgeuse
	{ "taalo protector",    TAALO_PROTECTOR_DEFINED    }, // Delta Vulpeculae
	{ "talking pet",        TALKING_PET_DEFINED        }, // Beta Orionis
	{ "thraddash",          THRADD_DEFINED             }, // Delta Draconis
	{ "urquan 0",           URQUAN0_DEFINED            },
	{ "urquan 1",           URQUAN1_DEFINED            },
	{ "urquan 2",           URQUAN2_DEFINED            },
	{ "urquan wreck",       URQUAN_WRECK_DEFINED       }, // Alpha Pavonis
	{ "utwig",              UTWIG_DEFINED              }, // Aquarii [constellation]
	{ "vux",                VUX_DEFINED                }, // Luyten [star group]
	{ "vux beast",          VUX_BEAST_DEFINED          }, // Delta Lyncis [I]
	{ "yehat",              YEHAT_DEFINED              }, // .. / Serpentis
	{ "zoq colony 0",       ZOQ_COLONY0_DEFINED        },
	{ "zoq colony 1",       ZOQ_COLONY1_DEFINED        },
	{ "zoq colony 2",       ZOQ_COLONY2_DEFINED        },
	{ "zoq colony 3",       ZOQ_COLONY3_DEFINED        },
	{ "zoq scout",          ZOQ_SCOUT_DEFINED          }, // Rigel
	{ "zoqfot",             ZOQFOT_DEFINED             }  // Alpha Tucanae
}; // Currently 70 total (correct number)

static int
PlotIdCompare (const void *id1, const void *id2)
{
#ifdef DEBUG_STARSEED
	log_add (log_Debug, "compare %s and %s.\n",
		((PlotIdMap *)id1)->idStr, ((PlotIdMap *)id2)->idStr);
#endif

	return strcmp (((PlotIdMap *)id1)->idStr, ((PlotIdMap *)id2)->idStr);
}

COUNT
PlotIdStrToIndex (const char *plotIdStr)
{
#ifdef DEBUG_STARSEED
	log_add (log_Debug, "START PlotIdStrToIndex %s.", plotIdStr);
#endif

	PlotIdMap key = { /* .idStr = */ plotIdStr, /* .id = */ ~0 };
	PlotIdMap *found = bsearch (&key, plotIdMap, ARRAY_SIZE (plotIdMap),
			sizeof plotIdMap[0], PlotIdCompare);

	if (found == NULL)
		return NUM_PLOTS + 1;

#ifdef DEBUG_STARSEED
	log_add (log_Debug, "END PlotIdStrToIndex %s %d.", plotIdStr, found->id);
#endif

	return found->id;
}



// Jitter returns a distance between 0..66.6% of the fleet's actual strength,
// weighted towards 20% median value.  We can adjust the jitter by changing
// the fraction at the end.
// (COUNT) sqrt (rand_val) gives a value 0..255 which leans heavy towards 255
// so subtract from 255 to receive a weighted towards zero jitter.
static COUNT
Jitter (COUNT str, UWORD rand_val)
{
	return (str * (SPHERE_RADIUS_INCREMENT / 2) *
			(255 - (COUNT) sqrt (rand_val)) / 256) * 2 / 3;
}

static void
JitDebug (FLEET_INFO *FleetPtr, UWORD rand_val_x, UWORD rand_val_y)
{
	static const char * const fleet_name[] =
			{"ERROR", "Arilou", "CHMMR", "Earthling", "Orz", "Pkunk",
			"Shofixti", "Spathi", "Supox", "Thraddash", "Utwig", "VUX",
			"Yehat", "Melnorme", "Druuge", "Ilwrath", "Mycon", "Slylandro",
			"Umgah", "Ur Quan", "ZoqFotPik", "Syreen", "Kohr Ah",
			"Androsynth", "Chenjesu", "Mmrnmhrm"};
	COUNT str = (FleetPtr->actual_strength > 0 ?
			FleetPtr->actual_strength :
			WarEraStrength (FleetPtr->SpeciesID));
	fprintf (stderr, "%s Fleet %d: Actual Str %d; WarEra Str %d; ",
			fleet_name[FleetPtr->SpeciesID > 25 ? 0 : FleetPtr->SpeciesID],
			FleetPtr->SpeciesID,
			FleetPtr->actual_strength * SPHERE_RADIUS_INCREMENT / 2,
			WarEraStrength (FleetPtr->SpeciesID) * SPHERE_RADIUS_INCREMENT / 2);
	fprintf (stderr, "Rand X %d (%d); Rand Y %d (%d)\n",
			rand_val_x, (255 - (COUNT) sqrt (rand_val_x)),
			rand_val_y, (255 - (COUNT) sqrt (rand_val_y)));
	fprintf (stderr, "		Jit X %d%% Jit Y %d%%; (Jit X %d Jit Y %d)  ",
			(255 - (COUNT) sqrt (rand_val_x)) * 67 / 256,
			(255 - (COUNT) sqrt (rand_val_y)) * 67 / 256,
			Jitter (str, rand_val_x),
			Jitter (str, rand_val_y));
	fprintf (stderr, "%05.1f : %05.1f  units.\n",
			(float) Jitter (str, rand_val_x) / 10,
			(float) Jitter (str, rand_val_y) / 10);
}

// Provide the default fleet movement or war era position for the
// given fleet and plot ID being visited
static POINT
DefaultFleetLocation (SPECIES_ID SpeciesID, COUNT visit)
{
	POINT war_loc[] = { WAR_ERA_LOCATIONS };
#ifdef DEBUG_STARSEED
	fprintf (stderr, "Seeding hard coded location for fleet %d (plot %d).\n",
			SpeciesID, visit);
#endif

	if (visit == WAR_ERA)
		return war_loc[SpeciesID - 1]; // War era map

	// We need to return plot specific coordinates here
	// We also assume we only care about fleet movements,
	// as initial fleet positions are loaded from the ship files.
	switch (SpeciesID)
	{
		case CHMMR_ID:
				return (POINT) { 577, 2509}; // Homeworld
		case PKUNK_ID:
			if (visit == YEHAT_DEFINED)
				return (POINT) {4970,  400}; // Rejoin Yehat
			else
				return (POINT) { 502,  401}; // Return homeworld
		case SHOFIXTI_ID:
			return (POINT) {2908,  269}; // Reborn at homeworld
		case SUPOX_ID:
			if (visit == SAMATRA_DEFINED)
				return (POINT) {6479, 7541}; // Attack Kohr-Ah
			else
				return (POINT) {7468, 9246}; // Return homeworld
		case THRADDASH_ID:
			if (visit == SAMATRA_DEFINED)
				return (POINT) {4879, 7201}; // Attack Kohr-Ah
			else
				return (POINT) {2535, 8358}; // Return homeworld
		case UTWIG_ID:
			if (visit == SAMATRA_DEFINED)
				return (POINT) {7208, 7000}; // Attack Kohr-Ah
			else
				return (POINT) {8534, 8797}; // Return homeworld
		case YEHAT_ID:
			if (visit == YEHAT_DEFINED)
				return (POINT) {5150,    0}; // Here there be rebels
			else
				return (POINT) {4970,   40}; // Filthy Royalists
		case ILWRATH_ID:
			if (visit == THRADD_DEFINED)
				return (POINT) {2500, 8070}; // Thraddash/Ilwrath zone
			else if (visit == PKUNK_DEFINED)
				return (POINT) {  48, 1700}; // Attacking Pkunk (unused?)
			else
				return (POINT) { 215, 3630}; // Homeworld (extended lore)
		case MYCON_ID:
			if (visit == MYCON_TRAP_DEFINED)
				return (POINT) {6858,  577}; // Goin to the party
			else
				return (POINT) {6392, 2200}; // Going back home
		case UMGAH_ID:
			if (visit == SAMATRA_DEFINED)
				return (POINT) {5288, 4892}; // Compelled to seek death
		case SYREEN_ID:
			if (visit == MYCON_TRAP_DEFINED)
				return (POINT) {6858,  577}; // Goin to the party
			else
				return (POINT) {4125, 3770}; // Going back home
		default:
			fprintf (stderr, "%s %d / plot %d combo.\n",
					"DefaultFleetLocation called with bad fleet",
					SpeciesID, visit);
			return (POINT) {0, 0};
	}
}

// Provide the war era strength for the given species ID (from fleet).
COUNT
WarEraStrength (SPECIES_ID SpeciesID)
{
	COUNT strengths[] = { WAR_ERA_STRENGTHS };

	return strengths[SpeciesID - 1] / SPHERE_RADIUS_INCREMENT * 2;
}

// Provide the homeworld plot ID for the given species ID (from fleet).
static COUNT
Homeworld (SPECIES_ID SpeciesID)
{
	switch (SpeciesID)
	{
		case ARILOU_ID:
			return ARILOU_DEFINED;
		case CHMMR_ID:
			return CHMMR_DEFINED;
		case EARTHLING_ID:
			return SOL_DEFINED;
		case ORZ_ID:
			return ORZ_DEFINED;
		case PKUNK_ID:
			return PKUNK_DEFINED;
		case SHOFIXTI_ID:
			return SHOFIXTI_DEFINED;
		case SPATHI_ID:
			return SPATHI_DEFINED;
		case SUPOX_ID:
			return SUPOX_DEFINED;
		case THRADDASH_ID:
			return THRADD_DEFINED;
		case UTWIG_ID:
			return UTWIG_DEFINED;
		case VUX_ID:
			return VUX_DEFINED;
		case YEHAT_ID:
			return YEHAT_DEFINED;
		case MELNORME_ID:
			return MELNORME1_DEFINED; // I have my reasons
		case DRUUGE_ID:
			return DRUUGE_DEFINED;
		case ILWRATH_ID:
			return ILWRATH_DEFINED;
		case MYCON_ID:
			return MYCON_DEFINED;
		case SLYLANDRO_ID:
			return SLYLANDRO_DEFINED;
		case UMGAH_ID:
			return TALKING_PET_DEFINED;
		case UR_QUAN_ID:
			return SAMATRA_DEFINED;
		case ZOQFOTPIK_ID:
			return ZOQFOT_DEFINED;
		case SYREEN_ID:
			return SYREEN_DEFINED;
		case KOHR_AH_ID:
			return SAMATRA_DEFINED;
		case ANDROSYNTH_ID:
			return ANDROSYNTH_DEFINED;
		case CHENJESU_ID:
			return CHMMR_DEFINED;
		case MMRNMHRM_ID:
			return MOTHER_ARK_DEFINED;
		default:
			fprintf(stderr, "Homeworld %s %d.\n",
					"(Fleet ID) called with bad fleet ID", SpeciesID);
			return NUM_PLOTS;
	}
}

// For debugging purposes, generate a bunch of seeds and then
// calculate how many fall into each time category.
static void
SeedDEBUG ()
{
#define SAMPLE_SIZE 1000
#define START 123000
	SDWORD save = optCustomSeed;
	//COUNT histogram[100] = {[0 ... 99] = 0};
	COUNT histogram[100] = { 0 };
	COUNT decisec;
	clock_t start_clock;
	BOOLEAN myRNG = false;
	for (decisec = 0; decisec < 100; decisec++)
		histogram[decisec] = 0;

	if (!StarGenRNG)
	{
		fprintf (stderr, "****Seed Debug Creating a STAR GEN RNG****\n");
		StarGenRNG = RandomContext_New ();
		myRNG = true;
	}
	RandomContext_SeedRandom (StarGenRNG, 123456);
	for (optCustomSeed = START; optCustomSeed < (START + SAMPLE_SIZE);
		optCustomSeed++)
	{
		start_clock = clock ();
		fprintf (stderr, "\n\n\nStarting seed %d... ", optCustomSeed);
		InitPlot (plot_map);
		fprintf (stderr, "seeding stars %d... ", optCustomSeed);
		SeedStarmap (star_array);
		fprintf (stderr, "seeding plots %d... ", optCustomSeed);
		if (SeedPlot (plot_map, star_array) < NUM_PLOTS)
		{
			fprintf (stderr, "Failed to seed %d. ", optCustomSeed);
			decisec = 98;
		}
		else
			decisec = (double)(clock () - start_clock) / 100000;
		fprintf (stderr, "Complete %6.6f seconds.\n",
			(double)(clock () - start_clock) / 1000000);
		if (decisec > 99)
			decisec = 99;
		histogram[decisec]++;
	}
	for (decisec = 0; decisec < 100; decisec++)
	{
		if (decisec % 10 == 0) fprintf (stderr, "\n");
		fprintf (stderr, "%3d ", histogram[decisec]);
	}
	optCustomSeed = save;
	if (StarGenRNG && myRNG)
	{
		RandomContext_Delete (StarGenRNG);
		StarGenRNG = NULL;
	}
}

// Initialize the plot map, star array, and quasi portal map.
// This is called during either new or load, whether or not the new game is
// a seeded game as we will need to reset global variables regardless.
//
// Assumes the space for global arrays already allocated for:
// star_array - a copy of the starmap (starmap_array)
// plot_map - a plot array
// portal_map - a quasispace portal array
BOOLEAN
InitStarseed (BOOLEAN newgame)
{
	COUNT i;

#ifdef DEBUG_STARSEED_TRACE_V
	SeedDEBUG ();
	fprintf (stderr, "CurrentActivity %d\n", GLOBAL (CurrentActivity));
#endif

	DefaultStarmap (star_array);

	if (!StarSeed)
	{
		// Here we will split off, provide default plotmap, return
		// This makes it easier to integrate seemlessly old vs new
		DefaultPlot (plot_map, star_array);
		DefaultQuasispace (portal_map);

		// Done with StarGenRNG for now; will create later if moving fleets
		if (StarGenRNG)
			RandomContext_Delete (StarGenRNG);

		StarGenRNG = NULL;

		return TRUE;
	}

	if (!StarGenRNG)
	{
		StarGenRNG = RandomContext_New ();
		RandomContext_SeedRandom (StarGenRNG, optCustomSeed);
	}

	if (optSeedType == OPTVAL_MRQ)
	{
		DefaultPlot (plot_map, star_array);
		InitMelnormeRainbow (plot_map);
	}
	else // optSeedType == OPTVAL_STAR
	{
		InitPlot (plot_map);
	}

	SeedStarmap (star_array);

	if (GLOBAL (CurrentActivity) || !newgame)
	{
		if (SeedPlot (plot_map, star_array) != NUM_PLOTS)
		{
			log_add (log_Debug, "Seed Plot Failed.");

			if (StarGenRNG)
				RandomContext_Delete (StarGenRNG);

			StarGenRNG = NULL;

			return FALSE;
		}

		if (!SeedQuasispace (portal_map, plot_map, star_array))
		{
			log_add (log_Debug, "Seed Quasisapce Failed.");

			if (StarGenRNG)
				RandomContext_Delete (StarGenRNG);

			StarGenRNG = NULL;

			return FALSE;
		}
	}
	else
	{
		i = 0;

		// if it fails to seed the plot we need to roll the starmap too
		// otherwise load game will not be correct, it will have other
		// seed's stars and this seed's plot.  Boo.
		while (SeedPlot (plot_map, star_array) != NUM_PLOTS && i < 100)
		{
			log_add (log_Debug, "Seed %d failed (%d).", optCustomSeed++, ++i);
			SeedStarmap (star_array);
		}

		if (i >= 100)
		{
			log_add (log_Debug, "Seed Plot Failed.");

			if (StarGenRNG)
				RandomContext_Delete (StarGenRNG);

			StarGenRNG = NULL;

			return FALSE;
		}

		if (!SeedQuasispace (portal_map, plot_map, star_array))
		{
			log_add (log_Debug, "Seed Quasisapce Failed.");

			if (StarGenRNG)
				RandomContext_Delete (StarGenRNG);

			StarGenRNG = NULL;

			return FALSE;
		}
	}

#ifdef NEVER
	if (OOPS_ALL > 0)
	{
		for (i = 0; i < NUM_SOLAR_SYSTEMS; i++)
		{
			if (!star_array[i].Index)
				star_array[i].Index = OOPS_ALL;
		}
	}
#endif

	// In case the seed changed above, reset SIS
	GLOBAL_SIS (Seed) = optCustomSeed;

	// Done with StarGenRNG for now; will create later if moving fleets
	if (StarGenRNG)
		RandomContext_Delete (StarGenRNG);

	StarGenRNG = NULL;

	return (TRUE);
}

// SeedFleet is called during initial setup of a map.  Sets the fleet
// referenced in the FLEET_INFO pointer passed to the coordinates of that
// fleet's plot on the PLOT_LOCATION array passed.
// For Prime seed games this just returns, as the fleet does not relocate.
void
SeedFleet (FLEET_INFO *FleetPtr, PLOT_LOCATION *plotmap)
{
	if ((!StarSeed) || (optSeedType == OPTVAL_MRQ))
		return;
	if (!FleetPtr || !plotmap)
	{
		fprintf(stderr, "SeedFleet called with NULL PTR(s).\n");
		return;
	}
	FleetPtr->known_loc = SeedFleetLocation (FleetPtr, plotmap,
			(FleetPtr->SpeciesID == ILWRATH_ID) ? PKUNK_DEFINED : HOME);
	return;
}

// Helper define functions for SeedFleetLocation
//
// WARPATH gives an offset to the "warpoint" destination, to be multiplied
// by dist, in the direction of the warpather's home star.  This will scale
// the arguments based on total distance to provide a new center.
// {WARPATH_X (visit, dist) + jitter, WARPATH_Y (visit, dist) + jitter}
#define WARPATH_X(a, d) \
	(warpoint.x + (d) * (plotmap[home].star_pt.x - (a).x) / sqrt \
	((plotmap[home].star_pt.x - (a).x) * (plotmap[home].star_pt.x - (a).x) + \
	(plotmap[home].star_pt.y - (a).y) * (plotmap[home].star_pt.y - (a).y)))
#define WARPATH_Y(a, d) \
	(warpoint.y + (d) * (plotmap[home].star_pt.y - (a).y) / sqrt \
	((plotmap[home].star_pt.x - (a).x) * (plotmap[home].star_pt.x - (a).x) + \
	(plotmap[home].star_pt.y - (a).y) * (plotmap[home].star_pt.y - (a).y)))

// This points your jitter towards or away from "a" in X, Y directions
#define TOWARD_X(a) \
	((plotmap[home].star_pt.x < plotmap[(a)].star_pt.x) ? 1 : -1)
#define TOWARD_Y(a) \
	((plotmap[home].star_pt.y < plotmap[(a)].star_pt.y) ? 1 : -1)
#define AWAY_X(a) \
	((plotmap[home].star_pt.x > plotmap[(a)].star_pt.x) ? 1 : -1)
#define AWAY_Y(a) \
	((plotmap[home].star_pt.y > plotmap[(a)].star_pt.y) ? 1 : -1)

// For those with no toward/away you can randomly jitter +/-
#define HALF_X (rand_val_x % 2 ? 1 : -1)
#define HALF_Y (rand_val_y % 2 ? 1 : -1)

// 1/5 of the time we flip X, or Y, or both for some races.  Why?  Why not!
#define FIFTH_X ((rand_val_x * rand_val_y) % 10 ? 1 : -1)
#define FIFTH_Y ((rand_val_x + rand_val_y) % 5 ? 1 : -1)

// SeedFleetLocation is called when a fleet needs to be located or relocated.
// It will return the center for the SOI of the race listed, or if visit
// plot ID != HOME, another value as dictated by the interaction of the two.
// Then the location is "jittered".  Essentially this function maps between a
// fleet/race ID and the plot IDs.
// For PrimeSeed games this will need to look up the hard coded fleet movements
// or resets which were part of gameev.c, or the war era map.
POINT
SeedFleetLocation (FLEET_INFO *FleetPtr, PLOT_LOCATION *plotmap, COUNT visit)
{
	UWORD rand_val_x, rand_val_y;
	COUNT home;              // Plot ID of the homeworld for the fleet
	COUNT strength;          // Strength of the fleet
	POINT warpoint;          // location being visited, or offset for samatra
	POINT location = {0, 0}; // The results of the seeding
	BOOLEAN myRNG = false;   // If you create RNG, clean up RNG
	UNICODE buf[256] = "";   // For debug string

	if (!FleetPtr || !plotmap)
	{
		fprintf (stderr, "SeedFleetLocation called with NULL PTR(s).\n");
		return (POINT) {~0, ~0};
	}

	// Firstly, handle hard coded data from prime seed
	if (!StarSeed || optSeedType == OPTVAL_MRQ)
		return DefaultFleetLocation (FleetPtr->SpeciesID, visit);

	home = Homeworld (FleetPtr->SpeciesID);
	if (home >= NUM_PLOTS)
		return (POINT) {~0, ~0}; // Error already messaged in Homeworld ().
	if (visit >= NUM_PLOTS && visit != WAR_ERA && visit != HOME)
	{
		fprintf (stderr, "%s %d\n",
				"SeedFleet called with invalid away plot ID", visit);
		return (POINT) {~0, ~0};
	}
	if (visit < NUM_PLOTS && !plotmap[visit].star)
	{
		fprintf (stderr, "%s %d has a NULL star pointer.\n",
				"SeedFleet called, but away plot ID", visit);
		return (POINT) {~0, ~0};
	}
	if (!plotmap[home].star)
	{
		fprintf (stderr, "%s %d has a NULL star pointer.\n",
				"SeedFleet called, but home plot ID", home);
		return (POINT) {~0, ~0};
	}

	if (!StarGenRNG)
	{
#ifdef DEBUG_STARSEED
		fprintf (stderr, "SeedFleet creating a STAR GEN RNG\n");
#endif
		StarGenRNG = RandomContext_New ();
		myRNG = true;
	}
	RandomContext_SeedRandom (StarGenRNG,
			GetRandomSeedForStar (plotmap[home].star));
	rand_val_x = RandomContext_Random (StarGenRNG);
	rand_val_y = RandomContext_Random (StarGenRNG);
	if (visit > 0 && visit != SAMATRA_DEFINED && visit < NUM_PLOTS)
	{
		RandomContext_SeedRandom (StarGenRNG,
				GetRandomSeedForStar (plotmap[visit].star));
		rand_val_x += RandomContext_Random (StarGenRNG) % sizeof (UWORD);
		rand_val_y += RandomContext_Random (StarGenRNG) % sizeof (UWORD);
		// If there's a conflict, this will assist in WARPATH
		warpoint = plotmap[visit].star_pt;
	}
	else if (visit == SAMATRA_DEFINED)
	{
	// Contrary to other fleet movements, I don't want to jitter from
	// the SAMATRA center.  Pick a spot nearby and then jitter from there.
	// First, imagine a coord near SAMATRA that Utwig/Supox/Thraddash can
	// sort of share (it will bias in the general direction of home).
		RandomContext_SeedRandom (StarGenRNG, GetRandomSeedForStar
				(plotmap[visit].star));
		UWORD rand_val_s = RandomContext_Random (StarGenRNG);
		warpoint = (POINT) {
				plotmap[visit].star_pt.x +
				LOBYTE (rand_val_s) * 2 * AWAY_X (visit),
				plotmap[visit].star_pt.y +
				HIBYTE (rand_val_s) * 2 * AWAY_Y (visit)};

		snprintf (buf, sizeof (buf), "'Sa-Matra' center %05.1f : %05.1f\n",
				(float) warpoint.x / 10, (float) warpoint.y / 10);
	}
	else
		warpoint = plotmap[home].star_pt; // just in case

	strength = (visit == WAR_ERA ? WarEraStrength (FleetPtr->SpeciesID) :
			FleetPtr->actual_strength);

	switch (FleetPtr->SpeciesID)
	{
		case ARILOU_ID: // Arilou don't jitter
			location = plotmap[home].star_pt;
			break;
		case CHMMR_ID: // Jitter towards Mmrnmhrm home
			location = (POINT) {
					plotmap[home].star_pt.x + TOWARD_X (MOTHER_ARK_DEFINED) *
					FIFTH_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y + TOWARD_Y (MOTHER_ARK_DEFINED) *
					FIFTH_Y * Jitter (strength, rand_val_y)};
			break;
		case EARTHLING_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case ORZ_ID: // Jitter towards the playground
			location = (POINT) {
					plotmap[home].star_pt.x +
					TOWARD_X (TAALO_PROTECTOR_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					TOWARD_Y (TAALO_PROTECTOR_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case PKUNK_ID: // Jitter away from Ilwrath / home from Yehat
			if (visit == YEHAT_DEFINED)
			{
				location = (POINT) {
						plotmap[visit].star_pt.x +
						AWAY_X (visit) * FIFTH_X *
						Jitter (strength, rand_val_x),
						plotmap[visit].star_pt.y +
						AWAY_Y (visit) * FIFTH_Y *
						Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					AWAY_X (ILWRATH_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					AWAY_Y (ILWRATH_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case SHOFIXTI_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					TOWARD_X (YEHAT_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					TOWARD_Y (YEHAT_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case SPATHI_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case SUPOX_ID: // Jitter towards Utwig
			if (visit == SAMATRA_DEFINED)
			{
				// 1200 distance times warpath
				// Then jitter fleet away from Utwig, for reasons
				location = (POINT) {
						WARPATH_X (warpoint, 1200) +
						AWAY_X (UTWIG_DEFINED) *
						Jitter (strength, rand_val_x),
						WARPATH_Y (warpoint, 1200) +
						AWAY_Y (UTWIG_DEFINED) *
						Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					TOWARD_X (UTWIG_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					TOWARD_Y (UTWIG_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case THRADDASH_ID:
			if (visit == SAMATRA_DEFINED)
			{
				// 1200 distance times warpath
				// Bias away from the aqua helix because thraddash.
				location = (POINT) {
						WARPATH_X (warpoint, 1200) +
						AWAY_X (AQUA_HELIX_DEFINED) *
						Jitter (strength, rand_val_x),
						WARPATH_Y (warpoint, 1200) +
						AWAY_Y (AQUA_HELIX_DEFINED) *
						Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					TOWARD_X (AQUA_HELIX_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					TOWARD_Y (AQUA_HELIX_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case UTWIG_ID: // Jitter towards Supox
			if (visit == SAMATRA_DEFINED)
			{
				// 1200 distance times warpath
				// Then jitter fleet away from Supox, for reasons
				location = (POINT) {
						WARPATH_X (warpoint, 1200) +
						AWAY_X (SUPOX_DEFINED) *
						Jitter (strength, rand_val_x),
						WARPATH_Y (warpoint, 1200) +
						AWAY_Y (SUPOX_DEFINED) *
						Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					TOWARD_X (SUPOX_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					TOWARD_Y (SUPOX_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case VUX_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case YEHAT_ID: // Jitter towards Shofixti.  Except rebels.
			if (visit == YEHAT_DEFINED)
			{
				location = (POINT) {
						plotmap[home].star_pt.x +
						AWAY_X (SHOFIXTI_DEFINED) * FIFTH_X *
						Jitter (strength, rand_val_x),
						plotmap[home].star_pt.y +
						AWAY_Y (SHOFIXTI_DEFINED) * FIFTH_Y *
						Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					TOWARD_X (SHOFIXTI_DEFINED) * FIFTH_X *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					TOWARD_Y (SHOFIXTI_DEFINED) * FIFTH_Y *
					Jitter (strength, rand_val_y)};
			break;
		case MELNORME_ID:
			break;
		case DRUUGE_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case ILWRATH_ID: // Jitter towards victims
			if (visit == THRADD_DEFINED) // default 290 distance
			{
				// Set the X and Y coords based on being 500 units away
				// from the target along the warpath.
				location = (POINT) {
						WARPATH_X (warpoint, 500) +
						TOWARD_X (visit) * Jitter (strength, rand_val_x),
						WARPATH_Y (warpoint, 500) +
						TOWARD_Y (visit) * Jitter (strength, rand_val_y)};
				snprintf (buf, sizeof (buf), "%s %05.1f : %05.1f\n",
						"ILWRATH x THRADDASH",
						(float) location.x / 10, (float) location.y / 10);
				break;
			}
			if (visit == PKUNK_DEFINED) // default 1270 distance
			{
				warpoint = plotmap[visit].star_pt;
				location = (POINT) {
						WARPATH_X (warpoint, 1400) +
						TOWARD_X (visit) * Jitter (strength, rand_val_x),
						WARPATH_Y (warpoint, 1400) +
						TOWARD_Y (visit) * Jitter (strength, rand_val_y)};
				snprintf (buf, sizeof (buf), "%s %05.1f : %05.1f\n",
						"ILWRATH x PKUNK",
						(float) location.x / 10, (float) location.y / 10);
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case MYCON_ID:
			if (visit == MYCON_TRAP_DEFINED)
			{
				location = (POINT) {
						plotmap[visit].star_pt.x +
						AWAY_X (visit) * Jitter (strength, rand_val_x),
						plotmap[visit].star_pt.y +
						AWAY_Y (visit) * Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) { // Jitter towards sun device and eggs
					plotmap[home].star_pt.x +
					(plotmap[home].star_pt.x * 2 < 
					plotmap[SUN_DEVICE_DEFINED].star_pt.x + 
					plotmap[EGG_CASE2_DEFINED].star_pt.x / 2 +
					plotmap[EGG_CASE1_DEFINED].star_pt.x / 3 +
					plotmap[EGG_CASE0_DEFINED].star_pt.x / 6 ? 1 : -1) *
					Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					(plotmap[home].star_pt.y * 2 < 
					plotmap[SUN_DEVICE_DEFINED].star_pt.y + 
					plotmap[EGG_CASE2_DEFINED].star_pt.y / 2 +
					plotmap[EGG_CASE1_DEFINED].star_pt.y / 3 +
					plotmap[EGG_CASE0_DEFINED].star_pt.y / 6 ? 1 : -1) *
					Jitter (strength, rand_val_y)};
			break;
		case SLYLANDRO_ID:
			break;
		case UMGAH_ID:
			if (visit == SAMATRA_DEFINED)
			{
				// 2000 distance times warpath
				// Bias away from the umgah
				location = (POINT) {
						WARPATH_X (warpoint, 2000) +
						AWAY_X (TALKING_PET_DEFINED) *
						Jitter (strength, rand_val_x),
						WARPATH_Y (warpoint, 2000) +
						AWAY_Y (TALKING_PET_DEFINED) *
						Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case UR_QUAN_ID: // Halved jitter due to size
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_Y * Jitter (strength, rand_val_x) / 2,
					plotmap[home].star_pt.y +
					HALF_X + Jitter (strength, rand_val_y) / 2};
			break;
		case KOHR_AH_ID: // Halved jitter, swap x and y from UQ (same seed)
			location = (POINT) { // and ONE sign for a 90 degree turn
					plotmap[home].star_pt.x -
					HALF_X * Jitter (strength, rand_val_y) / 2,
					plotmap[home].star_pt.y +
					HALF_Y + Jitter (strength, rand_val_x) / 2};
			break;
		case ZOQFOTPIK_ID: // ZoqFot jitter is inverted (str - jit) away from
			location = (POINT) { // KA/UQ zone, then /2, gives 16% - 50% jit
					plotmap[home].star_pt.x + AWAY_X (SAMATRA_DEFINED) *
					(FleetPtr->actual_strength * SPHERE_RADIUS_INCREMENT / 2 -
						Jitter (strength, rand_val_x)) / 2,
					plotmap[home].star_pt.y + AWAY_Y (SAMATRA_DEFINED) *
					(FleetPtr->actual_strength * SPHERE_RADIUS_INCREMENT / 2 -
						Jitter (strength, rand_val_y)) / 2};
			break;
		case SYREEN_ID:
			if (visit == MYCON_TRAP_DEFINED)
			{
				location = (POINT) {
						plotmap[visit].star_pt.x +
						HALF_X * Jitter (strength, rand_val_x),
						plotmap[visit].star_pt.y +
						HALF_Y * Jitter (strength, rand_val_y)};
				break;
			}
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
		case ANDROSYNTH_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_y),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_x)};
			break;
		case CHENJESU_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_x),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_y)};
			break;
 		case MMRNMHRM_ID:
			location = (POINT) {
					plotmap[home].star_pt.x +
					HALF_X * Jitter (strength, rand_val_y),
					plotmap[home].star_pt.y +
					HALF_Y * Jitter (strength, rand_val_x)};
			break;
		default: break;
	}
	if (location.x < 0)
			location.x = 0;
	if (location.x >= MAX_X_UNIVERSE)
			location.x = MAX_X_UNIVERSE - 1;
	if (location.y < 0)
			location.y = 0;
	if (location.y >= MAX_Y_UNIVERSE)
			location.y = MAX_Y_UNIVERSE - 1;

#ifdef DEBUG_STARSEED
	JitDebug (FleetPtr, rand_val_x, rand_val_y);
	if (buf[0])
		fprintf (stderr, "%s", buf);
#endif
	if (StarGenRNG && myRNG)
	{
		RandomContext_Delete (StarGenRNG);
		StarGenRNG = NULL;
	}
	return (location);
}

static SPECIES_ID ship[] =
	{
			CHMMR_ID, ORZ_ID, UTWIG_ID, YEHAT_ID,                  // Capital
			MYCON_ID, UR_QUAN_ID, KOHR_AH_ID, CHENJESU_ID,         // Capital
			ARILOU_ID, PKUNK_ID, SPATHI_ID, SUPOX_ID, MELNORME_ID, // Escort
			DRUUGE_ID, SLYLANDRO_ID, ANDROSYNTH_ID, MMRNMHRM_ID,   // Escort
			EARTHLING_ID, SHOFIXTI_ID, THRADDASH_ID, VUX_ID,       // Scout
			ILWRATH_ID, UMGAH_ID, ZOQFOTPIK_ID, SYREEN_ID          // Scout
	};

static SPECIES_ID *capital = ship;
#define NUM_CAPITALS 8
static SPECIES_ID *escort = &(ship[NUM_CAPITALS]);
#define NUM_ESCORTS 9
static SPECIES_ID *scout = &(ship[NUM_CAPITALS + NUM_ESCORTS]);
#define NUM_SCOUTS 8
#define NUM_SHIPS (NUM_CAPITALS + NUM_ESCORTS + NUM_SCOUTS)

// Returns the array index in ship array for a specific SpeciesID.
static inline COUNT ShipIndex (SPECIES_ID SpeciesID)
{
	for (COUNT x = 0; x < NUM_SHIPS; x++)
		if (SpeciesID == ship[x])
			return x;
	return (NUM_SHIPS);
}

// Creates a ship map based on seed. We need up to two maps loaded
// at once to be able to handle the load/save game preview window.
static inline void SeedShipMap (SPECIES_ID *map, int seed)
{
	RandomContext *ShipGenRNG = RandomContext_New ();
	UWORD rand_val;
	SPECIES_ID *cMap = map;
	SPECIES_ID *eMap = &(map[NUM_CAPITALS]);
	SPECIES_ID *sMap = &(map[NUM_CAPITALS + NUM_ESCORTS]);
	COUNT x = 0;
	int saveSeedType = optSeedType;
	// Planet generation uses a different seeding math
	if (optSeedType == OPTVAL_PLANET)
		optSeedType = OPTVAL_MRQ;
	RandomContext_SeedRandom (ShipGenRNG, seed);
	for (x = 0; x < NUM_SHIPS; x++)
		map[x] = NUM_SPECIES_ID;
	for (x = 0; x < NUM_CAPITALS; x++)
	{
		rand_val = RandomContext_Random (ShipGenRNG) % NUM_CAPITALS;
		while (cMap[rand_val] != NUM_SPECIES_ID)
			rand_val = (rand_val + 1) % NUM_CAPITALS;
		cMap[rand_val] = capital[x];
	}
	for (x = 0; x < NUM_ESCORTS; x++)
	{
		rand_val = RandomContext_Random (ShipGenRNG) % NUM_ESCORTS;
		while (eMap[rand_val] != NUM_SPECIES_ID)
			rand_val = (rand_val + 1) % NUM_ESCORTS;
		eMap[rand_val] = escort[x];
	}
	for (x = 0; x < NUM_SCOUTS; x++)
	{
		rand_val = RandomContext_Random (ShipGenRNG) % NUM_SCOUTS;
		while (sMap[rand_val] != NUM_SPECIES_ID)
			rand_val = (rand_val + 1) % NUM_SCOUTS;
		sMap[rand_val] = scout[x];
	}
	if (ShipGenRNG)
	{
		RandomContext_Delete (ShipGenRNG);
		ShipGenRNG = NULL;
	}
	optSeedType = saveSeedType;
}

void
SwapStrings (STRING a, STRING b, COUNT ia, COUNT ib)
{
	UNICODE *swap = GetStringAddress (SetAbsStringTableIndex (b, ib));
	(SetAbsStringTableIndex (b, ib))->data =
			(SetAbsStringTableIndex (a, ia))->data;
	(SetAbsStringTableIndex (a, ia))->data = swap;
}

// Uses a ship map to map species ID to another species ID.
// When in load window, it uses two ship maps to fake a valid response.
SPECIES_ID
SeedShip (SPECIES_ID SpeciesID, BOOLEAN loadWindow)
{
	static int seedStamp = -1;
	static int sisStamp = -1;
	static SPECIES_ID shipMap[NUM_SHIPS];
	static SPECIES_ID shipWindowMap[NUM_SHIPS];
	SPECIES_ID target;
	COUNT index = NUM_SHIPS;

#ifdef DEBUG_SHIPSEED
	if (loadWindow)
		fprintf (stderr, "Calling SeedShip (load window) species %d, "
			"Seed %d, ShipSeed %s, SIS (Seed) %d, SIS (ShipSeed) %d\n",
			SpeciesID, optCustomSeed, optShipSeed ? "on" : "off",
			GLOBAL_SIS (Seed), GLOBAL_SIS (ShipSeed));
#endif
	if (seedStamp != optCustomSeed)
		SeedShipMap (shipMap, seedStamp = optCustomSeed);
	if (sisStamp != GLOBAL_SIS (Seed) && loadWindow)
		SeedShipMap (shipWindowMap, sisStamp = GLOBAL_SIS (Seed));

	target = SpeciesID;
	if ((index = ShipIndex (SpeciesID)) < NUM_SHIPS)
	{
		if (!loadWindow && optShipSeed)
			return shipMap[index];
		if (GLOBAL_SIS (ShipSeed) != 0)
			target = shipWindowMap[index];
		if (!optShipSeed)
			return target;
		for (index = 0; index < NUM_SHIPS; index++)
			if (shipMap[index] == target)
				break;
		if (index < NUM_SHIPS)
			return (ship[index]);
	}
	return target;
}

#ifdef NEVER
// Arilou 250 and why not Human, Slylandro
// Druuge 1400
// Ilwrath 1410 and Chmrr, Chenjesu technically
// Mycon 1070
// Orz 333 and Androsynth
// Pkunk 666
// Spathi 1000 and Mmrnmhrm (eventually)
// Supox 333	
// Thraddash 833
// Umgah 833 (poor Umgah are defined by their suffering)
// Ur Quan and Kohr Ah both 2666, and Syreen, KA/UQ and use the SAMATRA_DEFINED as homeworld
// Utwig 666
// VUX 900
// Yehat 750 and Shofixti
// Zoq Fot 320
/*
ARILOU_ID:
CHMMR_ID:
EARTHLING_ID:
ORZ_ID:
PKUNK_ID:
SHOFIXTI_ID:
SPATHI_ID:
SUPOX_ID:
THRADDASH_ID:
UTWIG_ID:
VUX_ID:
YEHAT_ID:
MELNORME_ID:
DRUUGE_ID:
ILWRATH_ID:
MYCON_ID:
SLYLANDRO_ID:
UMGAH_ID:
UR_QUAN_ID:
ZOQFOTPIK_ID:
SYREEN_ID:
KOHR_AH_ID:
ANDROSYNTH_ID:
CHENJESU_ID:
MMRNMHRM_ID:
*/

//
// Known location (SoI)		Map homeworld	offset		Jitter	Str		J/S %
// androsyn      0, 0,
// arilou        438, 6372,		438, 6372	same		0		250		0
// chenjesu      0, 0,
// chmmr         0, 0,
// druuge        9500, 2792,	9469, 2806	31, -14		34.015	1400	2.43
// human         1752, 1450,		same
// ilwrath       48, 1700,		229, 3666	Not using this one
// kohrah        6000, 6250,	6200, 5935	-200, 315	373.129	2666	14.00
// melnorme      MAX_X_UNIVERSE >> 1, MAX_Y_UNIVERSE >> 1,
// mmrnmhrm      0, 0,
// mycon         6392, 2200,	6291, 2208	101, -8		101.316	1070	9.47
// orz           3608, 2637,	3713, 2537	-113, 100	145.000	333		43.54
// pkunk         502, 401,		522, 525	-20, -124	125.603	666		18.86
// shofixti      0, 0,
// slylandr      333, 9812,		same
// spathi        2549, 3600,	2416, 3687	133, -87	158.928	1000	15.89
// supox         7468, 9246,	7414, 9124	54, 122		133.417	333		40.07
// syreen        0, 0,
// thradd        2535, 8358,	2535, 8358	same??		0		833		0
// umgah         1798, 6000,	1978, 5968	-180, 32	182.822	833		21.95
// urquan        5750, 6000,	6200, 5935	-450, 65	454.670	2666	17.05
// utwig         8534, 8797,	8630, 8693	-96, 104	141.534	666		21.25
// vux           4412, 1558,	4333, 1687	79, -129	151.268	900		16.80
// yehat         4970, 40,		4923, 294	47, -254	258.312	750		34.44
// zoqfot        3761, 5333,	4000, 5437	-239, -104	260.647	320		81.45
//
// Default starmaps for races and plots
// {{2908, 269}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), SHOFIXTI_DEFINED, 4, 82},
// {{4923, 294}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), YEHAT_DEFINED, 3, 74},
// {{ 522, 525}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), PKUNK_DEFINED, 3, 92},
// {{6858, 577}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), MYCON_TRAP_DEFINED, 0, 123},
// {{4681, 916}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), RAINBOW0_DEFINED, 6, 75},
// {{9333, 937}, MAKE_STAR (SUPER_GIANT_STAR, YELLOW_BODY, -1), MELNORME0_DEFINED, 2, 5},
// {{1559, 993}, MAKE_STAR (SUPER_GIANT_STAR, RED_BODY, -1), MELNORME1_DEFINED, 1, 80},
// {{1752, 1450}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), SOL_DEFINED, 0, 129},
// {{4333, 1687}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), VUX_DEFINED, 2, 88},
// {{3345, 1931}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), START_COLONY_DEFINED, 0, 98},
// {{3352, 1940}, MAKE_STAR (SUPER_GIANT_STAR, WHITE_BODY, -1), MELNORME2_DEFINED, 0, 97},
// {{4221, 1986}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), MAIDENS_DEFINED, 1, 100},
// {{6479, 2062}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), EGG_CASE1_DEFINED, 3, 71},
// {{2104, 2083}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), ZOQ_SCOUT_DEFINED, 0, 118},
// {{6291, 2208}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), MYCON_DEFINED, 5, 71},
// {{ 742, 2268}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), CHMMR_DEFINED, 0, 117},
// {{6395, 2312}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), SUN_DEVICE_DEFINED, 2, 12},
// {{3713, 2537}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), ORZ_DEFINED, 3, 86},
// {{3587, 2566}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), ANDROSYNTH_DEFINED, 7, 86},
// {{3654, 2587}, MAKE_STAR (SUPER_GIANT_STAR, GREEN_BODY, -1), MELNORME3_DEFINED, 1, 86},
// {{3721, 2619}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), TAALO_PROTECTOR_DEFINED, 4, 86},
// {{6008, 2631}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), EGG_CASE0_DEFINED, 2, 14},
// {{3499, 2648}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), EXCAVATION_SITE_DEFINED, 1, 87},
// {{6354, 2729}, MAKE_STAR (DWARF_STAR, WHITE_BODY, -1), EGG_CASE2_DEFINED, 3, 12},
// {{9469, 2806}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), DRUUGE_DEFINED, 6, 61},
// {{6020, 2979}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), RAINBOW1_DEFINED, 3, 13},
// {{9000, 3250}, MAKE_STAR (DWARF_STAR, RED_BODY, -1), ALGOLITES_DEFINED, 0, 113},
// {{2354, 3291}, MAKE_STAR (SUPER_GIANT_STAR, RED_BODY, -1), MELNORME4_DEFINED, 1, 106},
// {{1104, 3333}, MAKE_STAR (DWARF_STAR, WHITE_BODY, -1), MOTHER_ARK_DEFINED, 4, 84},
// {{1758, 3418}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), SPATHI_MONUMENT_DEFINED, 2, 108},
// {{ 229, 3666}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), ILWRATH_DEFINED, 1, 76},
// {{2416, 3687}, MAKE_STAR (GIANT_STAR, ORANGE_BODY, -1), SPATHI_DEFINED, 5, 109},
// {{4125, 3770}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), SYREEN_DEFINED, 0, 114},
// {{5937, 3937}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), SHIP_VAULT_DEFINED, 5, 10},
// {{5708, 4604}, MAKE_STAR (DWARF_STAR, RED_BODY, -1), URQUAN0_DEFINED, 0, 104},
// {{5006, 5011}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), URQUAN1_DEFINED, 3, 11},
// {{3679, 5068}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), ZOQ_COLONY0_DEFINED, 3, 17},
// {{7416, 5083}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), RAINBOW2_DEFINED, 3, 68},
// {{3770, 5250}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), ZOQ_COLONY1_DEFINED, 2, 17},
// {{7020, 5291}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), KOHRAH0_DEFINED, 2, 68},
// {{3416, 5437}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), ZOQ_COLONY3_DEFINED, 2, 16},
// {{4000, 5437}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), ZOQFOT_DEFINED, 1, 18},
// {{3937, 5625}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), ZOQ_COLONY2_DEFINED, 2, 18},
// {{9645, 5791}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), BURVIXESE_DEFINED, 0, 130},
// {{6200, 5935}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), SAMATRA_DEFINED, 4, 21},
// {{1978, 5968}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), TALKING_PET_DEFINED, 2, 54},
// {{4625, 6000}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), URQUAN2_DEFINED, 1, 131},
// {{1578, 6668}, MAKE_STAR (SUPER_GIANT_STAR, GREEN_BODY, -1), MELNORME5_DEFINED, 1, 56},
// {{5145, 6958}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), KOHRAH1_DEFINED, 8, 28},
// {{8625, 7000}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), RAINBOW3_DEFINED, 1, 41},
// {{ 395, 7458}, MAKE_STAR (DWARF_STAR, BLUE_BODY, -1), RAINBOW4_DEFINED, 2, 60},
// {{6479, 7541}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), KOHRAH2_DEFINED, 0, 38},
// {{5875, 7729}, MAKE_STAR (SUPER_GIANT_STAR, YELLOW_BODY, -1), MELNORME6_DEFINED, 1, 34},
// {{2836, 7857}, MAKE_STAR (DWARF_STAR, WHITE_BODY, -1), RAINBOW5_DEFINED, 5, 53},
// {{ 562, 8000}, MAKE_STAR (GIANT_STAR, GREEN_BODY, -1), URQUAN_WRECK_DEFINED, 1, 59},
// {{5437, 8270}, MAKE_STAR (DWARF_STAR, RED_BODY, -1), RAINBOW6_DEFINED, 5, 48},
// {{2535, 8358}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), THRADD_DEFINED, 4, 53},
// {{2582, 8507}, MAKE_STAR (SUPER_GIANT_STAR, YELLOW_BODY, -1), MELNORME7_DEFINED, 1, 2},
// {{7666, 8666}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), RAINBOW7_DEFINED, 2, 46},
// {{2776, 8673}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), AQUA_HELIX_DEFINED, 6, 53},
// {{8630, 8693}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), UTWIG_DEFINED, 2, 3},
// {{8534, 8797}, MAKE_STAR (DWARF_STAR, ORANGE_BODY, -1), RAINBOW8_DEFINED, 3, 3},
// {{ 333, 8916}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), DESTROYED_STARBASE_DEFINED, 3, 57}, // here
// {{9960, 9042}, MAKE_STAR (GIANT_STAR, WHITE_BODY, -1), RAINBOW9_DEFINED, 0, 42},
// {{7414, 9124}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), SUPOX_DEFINED, 2, 47},
// {{8500, 9372}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), BOMB_DEFINED, 6, 45},
// {{9159, 9745}, MAKE_STAR (SUPER_GIANT_STAR, BLUE_BODY, -1), MELNORME8_DEFINED, 1, 4},
// {{5704, 9795}, MAKE_STAR (DWARF_STAR, YELLOW_BODY, -1), VUX_BEAST_DEFINED, 4, 49},
// {{ 333, 9812}, MAKE_STAR (DWARF_STAR, GREEN_BODY, -1), SLYLANDRO_DEFINED, 2, 27},
#endif
