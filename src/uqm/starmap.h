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
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#ifndef STARMAP_H_INCL_
#define STARMAP_H_INCL_

#include "libs/compiler.h"
#include "planets/planets.h"

#if defined(__cplusplus)
extern "C" {
#endif

// Moving NUM_HYPER_VORTICES here for portal map; one fewer than the map
// because of the Arilou homeworld.
#define NUM_SOLAR_SYSTEMS 502
#define NUM_HYPER_VORTICES 15

extern STAR_DESC *CurStarDescPtr;
// star_array is now a static buffer we will copy the starmap_array into, and
// then manipulate from there, so that original starmap is never altered.
extern STAR_DESC star_array[];
extern POINT *constel_array;

extern const STAR_DESC starmap_array[];

extern STAR_DESC* FindStar (STAR_DESC *pLastStar, POINT *puniverse,
		SIZE xbounds, SIZE ybounds);

// Populates buf with the full name of the star at pSD
// May not be used much any more ***
extern void GetClusterName (const STAR_DESC *pSD, UNICODE buf[]);

#define INTERNAL_STAR_INDEX -1

extern BOOLEAN isStarMarked (const int star_index,
		const char *marker_state);
extern void setStarMarked (const int star_index, const char *marker_state);

#if defined(__cplusplus)
}
#endif

#endif  /* STARMAP_H_INCL_ */

