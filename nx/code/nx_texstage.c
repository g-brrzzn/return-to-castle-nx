/*
===========================================================================
Return to Castle NX - Nintendo Switch port of iortcw (single player)
Copyright (C) 2026 Return to Castle NX contributors
GPLv3 with the additional terms in SP/COPYING.txt.
===========================================================================
*/

// nx_texstage.c -- the staging buffers of texture uploads, kept for the next one.
//
// Mesa's nvc0 driver writes every texture level through a linear staging
// buffer object, then has the GPU copy it into the tiled texture
// (nvc0_miptree_transfer_map / _unmap in Mesa 20.1). Each level gets a new
// buffer object (nouveau_bo_new), and the unmap frees it once the copy's fence
// has passed (nouveau_fence_unref_bo). On the Switch both are several requests
// to the GPU's services (nvmap create, allocate, map; unmap, free) plus a large
// malloc and free of the heap memory behind the buffer. The kit13 profile of
// two loads (label LA, escape1 and forest): nvIoctl 18.4 % of the samples
// (store_texsubimage and teximage_err most of it), and 850 of the 932 _free_r
// samples under those buffers' frees (newlib's free walking a bin of large free
// chunks): about 1.1 s of each 9-11 s load.
//
// Here a staging buffer whose copy has finished goes to a small cache instead
// of being freed, and the next upload of a level of the same size takes it
// back: no request to the GPU's services, no malloc, no free. A buffer only
// reaches the cache from the fence callback, so the GPU is done with it.
//
// All by --wrap, Mesa and libdrm_nouveau are not rebuilt:
//   nvc0_miptree_transfer_map / _unmap   mark the window in which the next
//                                        nouveau_bo_new is the staging buffer;
//   nouveau_bo_new                       takes a cached buffer of the same
//                                        device, flags and size;
//   nouveau_fence_unref_bo               keeps a staging buffer instead of
//                                        dropping it;
//   nouveau_bo_ref                       inside map and unmap: a staging buffer
//                                        dropped there (error path, read-only
//                                        transfer) is freed as before and forgotten;
//   GLimp_Shutdown                       frees the cache before the GL context
//                                        (and the device) go away.
// The cache is emptied when a load settles (nx_sys.c), so play keeps no memory.
//
// nx_texStage: 1 (default) keep staging buffers, up to NX_STAGE_MAX_BYTES; 0 off.

#include <switch.h>
#include <stdint.h>
#include <string.h>
#include <nouveau.h>

#include "nx_local.h"

int nx_texStage = 1;   // nx_sys.c copies the cvar here every frame

#define NX_STAGE_MAX_BYTES   ( 32u << 20 )
#define NX_STAGE_MAX_CACHED  512
#define NX_STAGE_LIVE_SLOTS  16384        // power of two; a load queues thousands before a fence passes

typedef struct {
	struct nouveau_bo *bo;
	struct nouveau_device *dev;
	uint64_t size;
	uint32_t flags;
	struct nouveau_bo **owner;   // the transfer's own field that holds it (&tx->rect[1].bo)
} nxStageBuf_t;

static Mutex nxStageLock;

// Staging buffers handed out and not yet back (open addressing by pointer).
static nxStageBuf_t nxStageLive[NX_STAGE_LIVE_SLOTS];
static int nxStageLiveCount;
#define NX_STAGE_TOMBSTONE ( (struct nouveau_bo *)(uintptr_t)1 )

// Buffers whose copy has finished, ready for the next upload of their size.
static nxStageBuf_t nxStageCache[NX_STAGE_MAX_CACHED];
static int nxStageCached;
static uint64_t nxStageCachedBytes;

// Inside nvc0_miptree_transfer_map or _unmap. In a map, the first
// nouveau_bo_new is the transfer's staging buffer (Mesa makes it first thing);
// any later one in the same map is not (nxStageWantNew is used up).
static int nxStageInMap;
static int nxStageInUnmap;
static int nxStageWantNew;
static int nxStageShutdown;   // inside GLimp_Shutdown: nothing new enters the cache

static unsigned nxStageHits, nxStageMisses, nxStageKept, nxStageDropped, nxStageFreedAtTrim;
static unsigned nxStageUntracked, nxStageFreedDirect;
static uint64_t nxStagePeakBytes;

int __real_nouveau_bo_new( struct nouveau_device *dev, uint32_t flags, uint32_t align,
	uint64_t size, union nouveau_bo_config *config, struct nouveau_bo **pbo );
void __real_nouveau_bo_ref( struct nouveau_bo *ref, struct nouveau_bo **pbo );
void __real_nouveau_fence_unref_bo( void *data );
void *__real_nvc0_miptree_transfer_map( void *pctx, void *res, unsigned level, unsigned usage,
	const void *box, void **ptransfer );
void __real_nvc0_miptree_transfer_unmap( void *pctx, void *transfer );
void __real_GLimp_Shutdown( void );

static unsigned NX_StageHash( const struct nouveau_bo *bo )
{
	uintptr_t p = (uintptr_t)bo;
	return (unsigned)( ( p >> 4 ) ^ ( p >> 16 ) ) & ( NX_STAGE_LIVE_SLOTS - 1 );
}

static int NX_StageLiveAdd( const nxStageBuf_t *b )
{
	unsigned i = NX_StageHash( b->bo ), n;

	if ( nxStageLiveCount >= NX_STAGE_LIVE_SLOTS / 2 ) {
		return 0;
	}
	for ( n = 0; n < NX_STAGE_LIVE_SLOTS; n++, i = ( i + 1 ) & ( NX_STAGE_LIVE_SLOTS - 1 ) ) {
		if ( !nxStageLive[i].bo || nxStageLive[i].bo == NX_STAGE_TOMBSTONE ) {
			nxStageLive[i] = *b;
			nxStageLiveCount++;
			return 1;
		}
	}
	return 0;
}

static int NX_StageLiveTake( const struct nouveau_bo *bo, struct nouveau_bo **owner, nxStageBuf_t *out )
{
	unsigned i = NX_StageHash( bo ), n;

	for ( n = 0; n < NX_STAGE_LIVE_SLOTS; n++, i = ( i + 1 ) & ( NX_STAGE_LIVE_SLOTS - 1 ) ) {
		if ( !nxStageLive[i].bo ) {
			return 0;
		}
		if ( nxStageLive[i].bo == bo ) {
			if ( owner && nxStageLive[i].owner != owner ) {
				return 0;
			}
			if ( out ) {
				*out = nxStageLive[i];
			}
			nxStageLive[i].bo = NX_STAGE_TOMBSTONE;
			nxStageLiveCount--;
			if ( !nxStageLiveCount ) {
				memset( nxStageLive, 0, sizeof( nxStageLive ) );   // drop the tombstones
			}
			return 1;
		}
	}
	return 0;
}

int __wrap_nouveau_bo_new( struct nouveau_device *dev, uint32_t flags, uint32_t align,
	uint64_t size, union nouveau_bo_config *config, struct nouveau_bo **pbo )
{
	nxStageBuf_t b;
	int i, ret;

	if ( !nxStageWantNew ) {
		return __real_nouveau_bo_new( dev, flags, align, size, config, pbo );
	}
	nxStageWantNew = 0;
	if ( !nx_texStage || config || align ) {
		return __real_nouveau_bo_new( dev, flags, align, size, config, pbo );
	}

	mutexLock( &nxStageLock );
	for ( i = nxStageCached - 1; i >= 0; i-- ) {
		if ( nxStageCache[i].dev == dev && nxStageCache[i].flags == flags && nxStageCache[i].size == size ) {
			break;
		}
	}
	if ( i >= 0 ) {
		b = nxStageCache[i];
		b.owner = pbo;
		if ( NX_StageLiveAdd( &b ) ) {
			nxStageCache[i] = nxStageCache[--nxStageCached];
			nxStageCachedBytes -= b.size;
			nxStageHits++;
			mutexUnlock( &nxStageLock );
			*pbo = b.bo;
			return 0;
		}
	}
	mutexUnlock( &nxStageLock );

	ret = __real_nouveau_bo_new( dev, flags, align, size, config, pbo );
	if ( ret == 0 && *pbo ) {
		b.bo = *pbo;
		b.dev = dev;
		b.size = size;
		b.flags = flags;
		b.owner = pbo;
		mutexLock( &nxStageLock );
		if ( !NX_StageLiveAdd( &b ) ) {
			nxStageUntracked++;
		}
		nxStageMisses++;
		mutexUnlock( &nxStageLock );
	}
	return ret;
}

// The fence callback of a finished copy: the GPU no longer reads the buffer.
void __wrap_nouveau_fence_unref_bo( void *data )
{
	nxStageBuf_t b;
	int keep = 0;

	mutexLock( &nxStageLock );
	if ( NX_StageLiveTake( (struct nouveau_bo *)data, NULL, &b ) ) {
		if ( nx_texStage && !nxStageShutdown && nxStageCached < NX_STAGE_MAX_CACHED
			&& nxStageCachedBytes + b.size <= NX_STAGE_MAX_BYTES ) {
			nxStageCache[nxStageCached++] = b;
			nxStageCachedBytes += b.size;
			if ( nxStageCachedBytes > nxStagePeakBytes ) {
				nxStagePeakBytes = nxStageCachedBytes;
			}
			nxStageKept++;
			keep = 1;
		} else {
			nxStageDropped++;
		}
	}
	mutexUnlock( &nxStageLock );
	if ( !keep ) {
		__real_nouveau_fence_unref_bo( data );
	}
}

// Inside a transfer's map or unmap, a staging buffer dropped directly through
// the transfer's own field (an error in the map, a read-only transfer) is freed
// as before; forget it so a later buffer at the same address is not taken for
// it. The pushbuf dropping its own reference (a flush inside the unmap, every
// 64 fence works) goes through another field and is not this.
void __wrap_nouveau_bo_ref( struct nouveau_bo *ref, struct nouveau_bo **pbo )
{
	if ( !ref && pbo && *pbo && ( nxStageInMap || nxStageInUnmap ) ) {
		mutexLock( &nxStageLock );
		if ( NX_StageLiveTake( *pbo, pbo, NULL ) ) {
			nxStageFreedDirect++;
		}
		mutexUnlock( &nxStageLock );
	}
	__real_nouveau_bo_ref( ref, pbo );
}

void *__wrap_nvc0_miptree_transfer_map( void *pctx, void *res, unsigned level, unsigned usage,
	const void *box, void **ptransfer )
{
	void *map;

	nxStageInMap = 1;
	nxStageWantNew = 1;
	map = __real_nvc0_miptree_transfer_map( pctx, res, level, usage, box, ptransfer );
	nxStageInMap = 0;
	nxStageWantNew = 0;
	return map;
}

void __wrap_nvc0_miptree_transfer_unmap( void *pctx, void *transfer )
{
	nxStageInUnmap = 1;
	__real_nvc0_miptree_transfer_unmap( pctx, transfer );
	nxStageInUnmap = 0;
}

// Frees every cached buffer (their copies are done: they reached the cache
// from the fence callback).
void NX_TexStageTrim( const char *why )
{
	static nxStageBuf_t list[NX_STAGE_MAX_CACHED];
	int n, i;

	mutexLock( &nxStageLock );
	n = nxStageCached;
	memcpy( list, nxStageCache, sizeof( list[0] ) * n );
	nxStageCached = 0;
	nxStageCachedBytes = 0;
	nxStageFreedAtTrim += n;
	mutexUnlock( &nxStageLock );

	for ( i = 0; i < n; i++ ) {
		__real_nouveau_bo_ref( NULL, &list[i].bo );
	}
	if ( why ) {
		NX_LogPrintf( "[RTC-LOAD] texture staging (nx_texStage %d, %s): %u reused, %u new, %u kept, %u freed "
			"(cache full), %u freed directly, %u untracked, %d freed now, %d in flight, peak %u KB\n", nx_texStage,
			why, nxStageHits, nxStageMisses, nxStageKept, nxStageDropped, nxStageFreedDirect, nxStageUntracked, n,
			nxStageLiveCount, (unsigned)( nxStagePeakBytes >> 10 ) );
	}
	nxStageHits = nxStageMisses = nxStageKept = nxStageDropped = nxStageFreedDirect = nxStageUntracked = 0;
	nxStagePeakBytes = 0;
}

// The cache goes before the context and its device; the copies still in flight
// finish while the context is destroyed and are freed as usual then.
void __wrap_GLimp_Shutdown( void )
{
	NX_TexStageTrim( "video shutdown" );
	nxStageShutdown = 1;
	__real_GLimp_Shutdown();
	mutexLock( &nxStageLock );
	memset( nxStageLive, 0, sizeof( nxStageLive ) );
	nxStageLiveCount = 0;
	mutexUnlock( &nxStageLock );
	nxStageShutdown = 0;
}
