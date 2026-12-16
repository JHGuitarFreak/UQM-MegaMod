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

#ifndef UQM_STARSEED_H_
#define UQM_STARSEED_H_

#include "starmap.h"
#include "hyper.h"
#include "races.h"

#if defined(__cplusplus)
extern "C" {
#endif

// The other part of PLOT_LOCATION
// star_pt is the coords where the plot is seeded, for public consumption.
// star is the pointer to the star description on the starmap on which this
// plotmap was seeded.
// Because Arilou have no hyperspace home, must keep star_pt.  Because "starmap"
// could be any variable, need to have pointer to star in map.
// dist_sq is the min or max distance to the plot in the array (it stores both),
// or the "weight" of the plot at that location when called reflexively.
// dist_sq is internal and accessed by the "PLOT_" defines on "plot" variable.
typedef struct plot_location
{
	POINT star_pt;
	STAR_DESC *star;
	DWORD dist_sq[NUM_PLOTS];
} PLOT_LOCATION;

// PORTAL_LOCATION aka portal_location.  The star_pt is the location in
// hyperspace, while quasi_pt is the location in quasispace.  The
// nearest_star variable is the pointer to the star description on the
// starmap provided of the nearest actual star.
typedef struct portal_location
{
	POINT star_pt;
	POINT quasi_pt;
	STAR_DESC *nearest_star;
} PORTAL_LOCATION;

// Global plot_map stores star_pt (coords) used while seeding into starmap
// Once seeded the plot_map will contain STAR_DESC pointers to the
// star locations on the starmap as well.
extern PLOT_LOCATION plot_map[NUM_PLOTS];

// Global portal_map stores "star_pt" coords to each portal's exit,
// as well as "quasi_pt" coords in quasispace, and the STAR_DESC of
// the "closest constellation" for naming purposes.
// Also Arilou homeworld but this is still mostly hardcoded.
extern PORTAL_LOCATION portal_map[NUM_HYPER_VORTICES + 1];

// A globally available seed for seeding the starmap and the plots it contains.
extern RandomContext *StarGenRNG;

// Returns the closest star to point p on the given starmap
extern STAR_DESC *FindNearestStar (STAR_DESC *starmap, POINT p);

// Returns the star in the closest constellation to point p on the starmap
// Constellation only returns stars with a Prefix > 0
extern STAR_DESC *FindNearestConstellation (STAR_DESC *starmap, POINT p);

// SeedFleetLocation moves the fleet to the plot location specified in visit.
extern POINT SeedFleetLocation (FLEET_INFO *FleetPtr, PLOT_LOCATION *plotmap,
	COUNT visit);
// SeedFleet does initial fleet placement for StarSeed
extern void SeedFleet (FLEET_INFO *FleetPtr, PLOT_LOCATION *plotmap);

// Resets the starmap given to the default values of the static starmap_array.
void DefaultStarmap (STAR_DESC *starmap);

// Seeds the provided starmap with no plot, random size and color.
// Super Giant Star does not generate randomly, these are MELNORME#_DEFINED
void SeedStarmap (STAR_DESC *starmap);

// Sets the plot to the default values of the provided starmap
void DefaultPlot (PLOT_LOCATION *plot, STAR_DESC *starmap);

// Sets the basic "push" framework of Melnormes and rainbow worlds
// and associated plot threads to other plot IDs.
void InitMelnormeRainbow (PLOT_LOCATION *plotmap);

// InitPlot sets the plotmap object up with the standard set of plot
// requirements based on the default UQM plot line.  This gives the required
// min/max distance of each plot laden star from related plot laden stars.
void InitPlot (PLOT_LOCATION *plotmap);

// SeedPlot seeds the initialized plot map into the starmap given
// It selects the next plot which needs to be... plotted... and places it into
// the starmap, setting the Index as appropriate, then iterates until all plots
// are placed.
COUNT SeedPlot (PLOT_LOCATION *plotmap, STAR_DESC *starmap);

// Sets the portal map to the default values of the static portalmap_array
void DefaultQuasispace (PORTAL_LOCATION *portalmap);

// Seeds the portal map, selecting valid locations referencing the
// provided plot map and star map.
BOOLEAN SeedQuasispace (PORTAL_LOCATION *portalmap, PLOT_LOCATION *plotmap,
		STAR_DESC *starmap);

// Converts the given plot string to the plot ID enum value,
// e.g. "pkunk" -> PKUNK_DEFINED
COUNT PlotIdStrToIndex (const char *plotIdStr);

// WarEraStrength gives the hard coded strength values (formerly an array)
extern COUNT WarEraStrength (SPECIES_ID SpeciesID);

// SeedShip handles ship seeding, used in build.c to handle the load window
extern SPECIES_ID SeedShip (SPECIES_ID SpeciesID, BOOLEAN loadWindow);

extern BOOLEAN InitStarseed (BOOLEAN newgame);

extern void SwapStrings (STRING a, STRING b, COUNT ia, COUNT ib);

#if defined(__cplusplus)
}
#endif

#endif /* UQM_STARSEED_H_ */