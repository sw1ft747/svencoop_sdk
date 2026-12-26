// DetourNavMesh.cpp
//
// Based on Detour/Recast (public domain)
//

#include "DetourNavMesh.h"

#include <math.h>
#include <string.h>

dtPolyRef dtNavMesh::getPolyRefBase(const dtMeshTile* tile) const
{
	if (!tile)
		return 0;
	const unsigned int it = (unsigned int)(tile - m_tiles);
	return ((dtPolyRef)tile->salt << (m_polyBits + m_tileBits)) | ((dtPolyRef)it << m_polyBits);
}

dtPolyRef dtNavMesh::getTileRef(const dtMeshTile* tile) const
{
	return getPolyRefBase(tile);
}

void dtNavMesh::calcTileLoc(const float* pos, int* tx, int* ty) const
{
	*tx = (int)floorf((pos[0] - m_orig[0]) / m_tileWidth);
	*ty = (int)floorf((pos[2] - m_orig[2]) / m_tileHeight);
}

dtStatus dtNavMesh::getTileAndPolyByRef(dtPolyRef ref, const dtMeshTile** tile, const dtPoly** poly) const
{
	if (!ref)
		return DT_FAILURE;

	const unsigned int salt = (ref >> (m_polyBits + m_tileBits)) & ((1 << m_saltBits) - 1);
	const unsigned int tileIdx = (ref >> m_polyBits) & ((1 << m_tileBits) - 1);
	const unsigned int polyIdx = ref & ((1 << m_polyBits) - 1);

	if (tileIdx >= (unsigned int)m_maxTiles)
		return DT_INVALID_STATE;

	const dtMeshTile* targetTile = &m_tiles[tileIdx];

	if (targetTile->salt != salt)
		return DT_INVALID_STATE;

	if (targetTile->header == 0)
		return DT_INVALID_STATE;

	if (polyIdx >= (unsigned int)targetTile->header->polyCount)
		return DT_INVALID_STATE;

	*tile = targetTile;
	*poly = &targetTile->polys[polyIdx];
	return DT_SUCCESS;
}

int dtNavMesh::getTilesAt(int x, int y, const dtMeshTile** tiles, int maxTiles) const
{
	int n = 0;
	const unsigned int hash = (unsigned int)x * 0x8da6b343 + (unsigned int)y * 0xd8163841;
	const dtMeshTile* t = m_posLookup[hash & m_tileLutMask];
	while (t)
	{
		if (t->header && x == t->header->tileX && y == t->header->tileY && n < maxTiles)
		{
			tiles[n++] = t;
		}
		t = t->next;
	}
	return n;
}

int dtNavMesh::getTileStateSize(const dtMeshTile* tile) const
{
	if (!tile)
		return 0;
	return sizeof(dtTileState) + sizeof(dtPolyState) * tile->header->polyCount;
}

void dtNavMesh::connectIntLinks(dtMeshTile* tile)
{
	if (tile && tile->header)
	{
		dtMeshHeader* header = tile->header;
		const dtPolyRef base = getPolyRefBase(tile);
		dtPoly* polys = tile->polys;
		dtLink* links = tile->links;

		for (int i = 0; i < header->polyCount; ++i)
		{
			dtPoly* poly = polys + i;
			poly->firstLink = DT_NULL_LINK;
			if (poly->getType() != DT_POLYTYPE_OFFMESH)
			{
				for (int j = poly->neighbCnt - 1; j >= 0; --j)
				{
					if (poly->refs[j] != 0 && !(poly->refs[j] & DT_EXT_LINK))
					{
						if (tile->firstLink != DT_NULL_LINK)
						{
							dtLink* link = links + tile->firstLink;
							const unsigned int firstLink = tile->firstLink;
							tile->firstLink = link->next;
							link->ref = base | (dtPolyRef)(poly->refs[j] - 1);
							link->edge = (unsigned char)j;
							link->internal = 0xff;
							link->pad[0] = 0;
							link->pad[1] = 0;
							link->next = poly->firstLink;
							poly->firstLink = firstLink;
						}
					}
				}
			}
		}
	}
}

void dtNavMesh::unconnectExtLinks(dtMeshTile* tile, dtMeshTile* prev)
{
	if (tile && prev)
	{
		const dtPolyRef base = getTileRef(prev);
		const unsigned int tileIdx = base >> m_polyBits;
		const unsigned int tileId = tileIdx & ((1 << m_tileBits) - 1);
		const dtMeshHeader* header = tile->header;
		dtPoly* polys = tile->polys;
		dtLink* links = tile->links;

		for (int i = 0; i < header->polyCount; ++i)
		{
			dtPoly* poly = polys + i;
			dtLink* link = poly->firstLink == DT_NULL_LINK ? 0 : links + poly->firstLink;
			dtLink* prevLink = 0;
			while (link)
			{
				if (link->internal != 0xff && ((link->ref >> m_polyBits) & ((1 << m_tileBits) - 1)) == (dtPolyRef)tileId)
				{
					const dtLink* next = link->next == DT_NULL_LINK ? 0 : links + link->next;
					if (prevLink)
						prevLink->next = link->next;
					else
						poly->firstLink = link->next;
					link->next = tile->firstLink;
					tile->firstLink = (unsigned int)(link - links);
					link = (dtLink *)next;
				}
				else
				{
					prevLink = link;
					link = link->next == DT_NULL_LINK ? 0 : links + link->next;
				}
			}
		}
	}
}

void dtNodePool::clear()
{
	memset(m_first, 0xff, m_hashSize * sizeof(unsigned short));
	m_nodeCount = 0;
}
