/* ioapi.h -- IO base function header for compress/uncompress .zip
   part of the MiniZip project - ( http://www.winimage.com/zLibDll/minizip.html )

         Copyright (C) 1998-2010 Gilles Vollant (minizip) ( http://www.winimage.com/zLibDll/minizip.html )

         Modifications for Zip64 support
         Copyright (C) 2009-2010 Mathias Svensson ( http://result42.com )

         For more info read MiniZip_info.txt

*/

#if defined(_WIN32) && (!(defined(_CRT_SECURE_NO_WARNINGS)))
        #define _CRT_SECURE_NO_WARNINGS
#endif

#if defined(__APPLE__) || defined(IOAPI_NO_64)
// In darwin and perhaps other BSD variants off_t is a 64 bit value, hence no need for specific 64 bit functions
#define FOPEN_FUNC(filename, mode) fopen(filename, mode)
#define FTELLO_FUNC(stream) ftello(stream)
#define FSEEKO_FUNC(stream, offset, origin) fseeko(stream, offset, origin)
#else
#define FOPEN_FUNC(filename, mode) fopen64(filename, mode)
#define FTELLO_FUNC(stream) ftello64(stream)
#define FSEEKO_FUNC(stream, offset, origin) fseeko64(stream, offset, origin)
#endif


#include "ioapi.h"
#ifdef __SWITCH__
#include <string.h>
#endif

voidpf call_zopen64 (const zlib_filefunc64_32_def* pfilefunc,const void*filename,int mode)
{
    if (pfilefunc->zfile_func64.zopen64_file != NULL)
        return (*(pfilefunc->zfile_func64.zopen64_file)) (pfilefunc->zfile_func64.opaque,filename,mode);
    else
    {
        return (*(pfilefunc->zopen32_file))(pfilefunc->zfile_func64.opaque,(const char*)filename,mode);
    }
}

long call_zseek64 (const zlib_filefunc64_32_def* pfilefunc,voidpf filestream, ZPOS64_T offset, int origin)
{
    if (pfilefunc->zfile_func64.zseek64_file != NULL)
        return (*(pfilefunc->zfile_func64.zseek64_file)) (pfilefunc->zfile_func64.opaque,filestream,offset,origin);
    else
    {
        uLong offsetTruncated = (uLong)offset;
        if (offsetTruncated != offset)
            return -1;
        else
            return (*(pfilefunc->zseek32_file))(pfilefunc->zfile_func64.opaque,filestream,offsetTruncated,origin);
    }
}

ZPOS64_T call_ztell64 (const zlib_filefunc64_32_def* pfilefunc,voidpf filestream)
{
    if (pfilefunc->zfile_func64.zseek64_file != NULL)
        return (*(pfilefunc->zfile_func64.ztell64_file)) (pfilefunc->zfile_func64.opaque,filestream);
    else
    {
        uLong tell_uLong = (*(pfilefunc->ztell32_file))(pfilefunc->zfile_func64.opaque,filestream);
        if ((tell_uLong) == MAXU32)
            return (ZPOS64_T)-1;
        else
            return tell_uLong;
    }
}

void fill_zlib_filefunc64_32_def_from_filefunc32(zlib_filefunc64_32_def* p_filefunc64_32,const zlib_filefunc_def* p_filefunc32)
{
    p_filefunc64_32->zfile_func64.zopen64_file = NULL;
    p_filefunc64_32->zopen32_file = p_filefunc32->zopen_file;
    p_filefunc64_32->zfile_func64.zerror_file = p_filefunc32->zerror_file;
    p_filefunc64_32->zfile_func64.zread_file = p_filefunc32->zread_file;
    p_filefunc64_32->zfile_func64.zwrite_file = p_filefunc32->zwrite_file;
    p_filefunc64_32->zfile_func64.ztell64_file = NULL;
    p_filefunc64_32->zfile_func64.zseek64_file = NULL;
    p_filefunc64_32->zfile_func64.zclose_file = p_filefunc32->zclose_file;
    p_filefunc64_32->zfile_func64.zerror_file = p_filefunc32->zerror_file;
    p_filefunc64_32->zfile_func64.opaque = p_filefunc32->opaque;
    p_filefunc64_32->zseek32_file = p_filefunc32->zseek_file;
    p_filefunc64_32->ztell32_file = p_filefunc32->ztell_file;
}



static voidpf  ZCALLBACK fopen_file_func OF((voidpf opaque, const char* filename, int mode));
static uLong   ZCALLBACK fread_file_func OF((voidpf opaque, voidpf stream, void* buf, uLong size));
static uLong   ZCALLBACK fwrite_file_func OF((voidpf opaque, voidpf stream, const void* buf,uLong size));
static ZPOS64_T ZCALLBACK ftell64_file_func OF((voidpf opaque, voidpf stream));
static long    ZCALLBACK fseek64_file_func OF((voidpf opaque, voidpf stream, ZPOS64_T offset, int origin));
static int     ZCALLBACK fclose_file_func OF((voidpf opaque, voidpf stream));
static int     ZCALLBACK ferror_file_func OF((voidpf opaque, voidpf stream));

static voidpf ZCALLBACK fopen_file_func (voidpf opaque, const char* filename, int mode)
{
    FILE* file = NULL;
    const char* mode_fopen = NULL;
    if ((mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER)==ZLIB_FILEFUNC_MODE_READ)
        mode_fopen = "rb";
    else
    if (mode & ZLIB_FILEFUNC_MODE_EXISTING)
        mode_fopen = "r+b";
    else
    if (mode & ZLIB_FILEFUNC_MODE_CREATE)
        mode_fopen = "wb";

    if ((filename!=NULL) && (mode_fopen != NULL))
        file = fopen(filename, mode_fopen);
    return file;
}

static voidpf ZCALLBACK fopen64_file_func (voidpf opaque, const void* filename, int mode)
{
    FILE* file = NULL;
    const char* mode_fopen = NULL;
    if ((mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER)==ZLIB_FILEFUNC_MODE_READ)
        mode_fopen = "rb";
    else
    if (mode & ZLIB_FILEFUNC_MODE_EXISTING)
        mode_fopen = "r+b";
    else
    if (mode & ZLIB_FILEFUNC_MODE_CREATE)
        mode_fopen = "wb";

    if ((filename!=NULL) && (mode_fopen != NULL))
        file = FOPEN_FUNC((const char*)filename, mode_fopen);
    return file;
}


static uLong ZCALLBACK fread_file_func (voidpf opaque, voidpf stream, void* buf, uLong size)
{
    uLong ret;
    ret = (uLong)fread(buf, 1, (size_t)size, (FILE *)stream);
    return ret;
}

static uLong ZCALLBACK fwrite_file_func (voidpf opaque, voidpf stream, const void* buf, uLong size)
{
    uLong ret;
    ret = (uLong)fwrite(buf, 1, (size_t)size, (FILE *)stream);
    return ret;
}

static long ZCALLBACK ftell_file_func (voidpf opaque, voidpf stream)
{
    long ret;
    ret = ftell((FILE *)stream);
    return ret;
}


static ZPOS64_T ZCALLBACK ftell64_file_func (voidpf opaque, voidpf stream)
{
    ZPOS64_T ret;
    ret = FTELLO_FUNC((FILE *)stream);
    return ret;
}

static long ZCALLBACK fseek_file_func (voidpf  opaque, voidpf stream, uLong offset, int origin)
{
    int fseek_origin=0;
    long ret;
    switch (origin)
    {
    case ZLIB_FILEFUNC_SEEK_CUR :
        fseek_origin = SEEK_CUR;
        break;
    case ZLIB_FILEFUNC_SEEK_END :
        fseek_origin = SEEK_END;
        break;
    case ZLIB_FILEFUNC_SEEK_SET :
        fseek_origin = SEEK_SET;
        break;
    default: return -1;
    }
    ret = 0;
    if (fseek((FILE *)stream, offset, fseek_origin) != 0)
        ret = -1;
    return ret;
}

static long ZCALLBACK fseek64_file_func (voidpf  opaque, voidpf stream, ZPOS64_T offset, int origin)
{
    int fseek_origin=0;
    long ret;
    switch (origin)
    {
    case ZLIB_FILEFUNC_SEEK_CUR :
        fseek_origin = SEEK_CUR;
        break;
    case ZLIB_FILEFUNC_SEEK_END :
        fseek_origin = SEEK_END;
        break;
    case ZLIB_FILEFUNC_SEEK_SET :
        fseek_origin = SEEK_SET;
        break;
    default: return -1;
    }
    ret = 0;

    if(FSEEKO_FUNC((FILE *)stream, offset, fseek_origin) != 0)
                        ret = -1;

    return ret;
}


static int ZCALLBACK fclose_file_func (voidpf opaque, voidpf stream)
{
    int ret;
    ret = fclose((FILE *)stream);
    return ret;
}

static int ZCALLBACK ferror_file_func (voidpf opaque, voidpf stream)
{
    int ret;
    ret = ferror((FILE *)stream);
    return ret;
}

#ifdef __SWITCH__
/* Return to Castle NX: the pk3s read through a buffer of our own.
   newlib reads through a 1 KB buffer, one request to the system's file service
   per refill, and drops its buffer at every seek: each file opened in a pk3
   was a seek and a read for its header, then a seek and reads for its data,
   which follows right after. Here a seek only moves the position: one 64 KB
   read holds a small file's header and data, and reads of 64 KB or more go
   straight to the caller's memory. Files opened for writing are plain. */
#define NXZ_BUF (64 * 1024)

/* Reading ahead (nx_pakPrefetch, set by nx_sys.c; off by default: kit11 measured
   it at -0.1 s a load, inside the noise). When the
   game reads on from where its last read ended (inflating a file), the next
   256 KB are read by a thread on core 2 while the main thread inflates what it
   has: reading the card and inflating overlap instead of taking turns. Reads
   elsewhere in a pk3 (a small file's header) stay as above. */
#include <switch.h>
#define NXZ_BIG (256 * 1024)
int nx_pakPrefetch = 0;

/* Small files read small (nx_pakSmallRead, set by nx_sys.c; 0 turns it off).
   kit11: most of a load's wait on the card was the 64 KB read at each small
   file's header, ~1000 files a map, most of them a few KB. unzip.c says, before
   it reads a file's header, how much the header and data take (nxz_hint): that
   one read is then cut to it, rounded up to 4 KB. */
int nx_pakSmallRead = 1;
static unsigned nxzSmall, nxzSmallKB;

void NX_PakSmallReadStats (unsigned *reads, unsigned *kb)
{
    *reads = nxzSmall; *kb = nxzSmallKB;
    nxzSmall = nxzSmallKB = 0;
}

enum { NXZ_IDLE, NXZ_ASKED, NXZ_READING, NXZ_READY };

typedef struct
{
    FILE *f;
    int writing;
    int err;
    ZPOS64_T pos;       /* the caller's position */
    ZPOS64_T bufPos;    /* the file offset of buf[0] */
    size_t bufLen;
    ZPOS64_T size;      /* (ZPOS64_T)-1 until a seek from the end asks */
    unsigned char *buf;
    size_t bufCap;
    ZPOS64_T lastEnd;   /* where the last read from the file ended */
    /* the read ahead: pbuf holds [pPos, pPos + pLen) once pState is READY */
    Mutex m;            /* held by whoever uses f, and around the p* fields */
    CondVar cv;
    int pState;
    ZPOS64_T pPos;
    size_t pLen;
    unsigned char *pbuf;
    int queued;
    int run;            /* 256 KB blocks read in a row, each from the last one's end */
    size_t hint;        /* bytes the next refill needs (nxz_hint), 0 if unknown */
} nxzfile_t;

/* One reader thread for every file, and a small queue of files to read ahead. */
#define NXZ_QUEUE 16
static Thread nxzThread;
static int nxzThreadState;      /* 0 not tried, 1 running, -1 could not start */
static Mutex nxzQueueLock;
static CondVar nxzQueueCv;
static nxzfile_t *nxzQueue[NXZ_QUEUE];
static int nxzQueued;
static nxzfile_t *nxzCurrent;   /* the file the thread is reading, or NULL */
static unsigned nxzAhead, nxzAheadUsed, nxzAheadWait;

void NX_PakPrefetchStats (unsigned *asked, unsigned *used, unsigned *waited)
{
    *asked = nxzAhead; *used = nxzAheadUsed; *waited = nxzAheadWait;
    nxzAhead = nxzAheadUsed = nxzAheadWait = 0;
}

static void nxz_threadMain (void *arg)
{
    (void)arg;
    for (;;)
    {
        nxzfile_t *z;
        int i;
        mutexLock(&nxzQueueLock);
        while (nxzQueued == 0)
            condvarWait(&nxzQueueCv, &nxzQueueLock);
        z = nxzQueue[0];
        for (i = 1; i < nxzQueued; i++)
            nxzQueue[i - 1] = nxzQueue[i];
        nxzQueued--;
        z->queued = 0;
        nxzCurrent = z;
        mutexUnlock(&nxzQueueLock);

        mutexLock(&z->m);
        if (z->pState == NXZ_ASKED)
        {
            size_t n = 0;
            z->pState = NXZ_READING;
            if (FSEEKO_FUNC(z->f, (long long)z->pPos, SEEK_SET) == 0)
                n = fread(z->pbuf, 1, NXZ_BIG, z->f);
            z->pLen = n;
            z->pState = NXZ_READY;
            condvarWakeAll(&z->cv);
        }
        mutexUnlock(&z->m);

        mutexLock(&nxzQueueLock);
        nxzCurrent = NULL;
        condvarWakeAll(&nxzQueueCv);
        mutexUnlock(&nxzQueueLock);
    }
}

/* Ask for [at, at + NXZ_BIG) to be read ahead; z->m is held. */
static void nxz_askAhead (nxzfile_t *z, ZPOS64_T at)
{
    if (nxzThreadState == 0)
    {
        mutexInit(&nxzQueueLock);
        condvarInit(&nxzQueueCv);
        /* core 2: the main thread runs on cores 0 and 1 */
        if (R_SUCCEEDED(threadCreate(&nxzThread, nxz_threadMain, NULL, NULL, 0x4000, 0x2B, 2)) &&
            R_SUCCEEDED(threadStart(&nxzThread)))
            nxzThreadState = 1;
        else
            nxzThreadState = -1;
    }
    if (nxzThreadState < 0)
        return;
    if (z->pbuf == NULL && (z->pbuf = (unsigned char *)malloc(NXZ_BIG)) == NULL)
        return;
    mutexLock(&nxzQueueLock);
    if (z->queued || nxzQueued < NXZ_QUEUE)
    {
        z->pPos = at;
        z->pLen = 0;
        z->pState = NXZ_ASKED;
        nxzAhead++;
        if (!z->queued)
        {
            nxzQueue[nxzQueued++] = z;
            z->queued = 1;
        }
        condvarWakeAll(&nxzQueueCv);
    }
    mutexUnlock(&nxzQueueLock);
}

static voidpf nxz_wrap (FILE *f, const char *mode)
{
    nxzfile_t *z;
    if (f == NULL)
        return NULL;
    z = (nxzfile_t *)calloc(1, sizeof(*z));
    if (z == NULL) { fclose(f); return NULL; }
    z->f = f;
    mutexInit(&z->m);
    condvarInit(&z->cv);
    z->writing = (mode[0] != 'r');
    z->size = (ZPOS64_T)-1;
    if (!z->writing)
    {
        setvbuf(f, NULL, _IONBF, 0);
        z->buf = (unsigned char *)malloc(NXZ_BUF);
        if (z->buf == NULL) { fclose(f); free(z); return NULL; }
        z->bufCap = NXZ_BUF;
    }
    return z;
}

static const char *nxz_mode (int mode)
{
    if ((mode & ZLIB_FILEFUNC_MODE_READWRITEFILTER) == ZLIB_FILEFUNC_MODE_READ)
        return "rb";
    if (mode & ZLIB_FILEFUNC_MODE_EXISTING)
        return "r+b";
    if (mode & ZLIB_FILEFUNC_MODE_CREATE)
        return "wb";
    return NULL;
}

static voidpf ZCALLBACK nxz_open64 (voidpf opaque, const void *filename, int mode)
{
    const char *m = nxz_mode(mode);
    if (filename == NULL || m == NULL)
        return NULL;
    return nxz_wrap(FOPEN_FUNC((const char *)filename, m), m);
}

static voidpf ZCALLBACK nxz_open (voidpf opaque, const char *filename, int mode)
{
    return nxz_open64(opaque, filename, mode);
}

static uLong ZCALLBACK nxz_read (voidpf opaque, voidpf stream, void *buf, uLong size)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    unsigned char *dst = (unsigned char *)buf;
    uLong done = 0;

    if (z->writing)
        return (uLong)fread(buf, 1, (size_t)size, z->f);
    while (size > 0)
    {
        size_t n;
        if (z->pos >= z->bufPos && z->pos < z->bufPos + z->bufLen)
        {
            n = (size_t)(z->bufPos + z->bufLen - z->pos);
            if (n > size)
                n = size;
            memcpy(dst, z->buf + (z->pos - z->bufPos), n);
            z->pos += n; dst += n; done += n; size -= n;
            continue;
        }
        {
            /* reading on from the last read's end: a file being inflated */
            int ahead = nx_pakPrefetch && z->lastEnd != 0 && z->pos == z->lastEnd;
            size_t want = NXZ_BUF;

            mutexLock(&z->m);
            /* the thread read (or is reading) this block: take it */
            if (z->pState != NXZ_IDLE && z->pPos == z->pos)
            {
                if (z->pState != NXZ_READY)
                    nxzAheadWait++;
                while (z->pState != NXZ_READY)
                    condvarWait(&z->cv, &z->m);
                z->pState = NXZ_IDLE;
                if (z->pLen > 0 && z->bufCap >= NXZ_BIG)
                {
                    unsigned char *t = z->buf;
                    z->buf = z->pbuf;
                    z->pbuf = t;
                    z->bufPos = z->pos;
                    z->bufLen = z->pLen;
                    z->lastEnd = z->pos + z->pLen;
                    nxzAheadUsed++;
                    if (z->pLen == NXZ_BIG && nx_pakPrefetch)
                        nxz_askAhead(z, z->lastEnd);
                    mutexUnlock(&z->m);
                    continue;
                }
            }
            /* a block asked for elsewhere: let a read under way end, drop it */
            while (z->pState == NXZ_READING)
                condvarWait(&z->cv, &z->m);
            z->pState = NXZ_IDLE;

            if (ahead && z->bufCap < NXZ_BIG)
            {
                unsigned char *b = (unsigned char *)malloc(NXZ_BIG);
                if (b != NULL)
                {
                    free(z->buf);
                    z->buf = b;
                    z->bufCap = NXZ_BIG;
                    z->bufLen = 0;
                }
            }
            if (ahead && z->bufCap >= NXZ_BIG)
                want = NXZ_BIG;
            else if (z->hint > 0 && nx_pakSmallRead)
            {
                size_t h = (z->hint + 4095) & ~(size_t)4095;
                if (h < want)
                {
                    want = h;
                    nxzSmall++;
                    nxzSmallKB += (unsigned)(h / 1024);
                }
            }
            z->hint = 0;
            /* read ahead only once a file streams: most files in a pk3 end
               within a block or two, and a block read past their end is lost */
            z->run = (want == NXZ_BIG) ? z->run + 1 : 0;
            if (FSEEKO_FUNC(z->f, (long long)z->pos, SEEK_SET) != 0)
            {
                z->err = 1;
                mutexUnlock(&z->m);
                break;
            }
            if (size >= want)
            {
                n = fread(dst, 1, (size_t)size, z->f);
                z->pos += n; done += n;
                z->lastEnd = z->pos;
                if (n < size && ferror(z->f))
                    z->err = 1;
                mutexUnlock(&z->m);
                break;
            }
            n = fread(z->buf, 1, want, z->f);
            z->bufPos = z->pos;
            z->bufLen = n;
            z->lastEnd = z->pos + n;
            if (n == want && want == NXZ_BIG && z->run >= 2)
                nxz_askAhead(z, z->lastEnd);
            mutexUnlock(&z->m);
        }
        if (n == 0)
        {
            if (ferror(z->f))
                z->err = 1;
            break;
        }
    }
    return done;
}

/* unzip.c: the next read at the current position needs `bytes`. Only for our
   own reader; any other is left alone. */
void nxz_hint (const zlib_filefunc64_32_def *ff, voidpf stream, ZPOS64_T bytes)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    if (ff == NULL || stream == NULL || ff->zfile_func64.zread_file != nxz_read || z->writing)
        return;
    z->hint = bytes < NXZ_BUF ? (size_t)bytes : 0;
}

static uLong ZCALLBACK nxz_write (voidpf opaque, voidpf stream, const void *buf, uLong size)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    return z->writing ? (uLong)fwrite(buf, 1, (size_t)size, z->f) : 0;
}

static ZPOS64_T ZCALLBACK nxz_tell64 (voidpf opaque, voidpf stream)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    return z->writing ? (ZPOS64_T)FTELLO_FUNC(z->f) : z->pos;
}

static long ZCALLBACK nxz_seek64 (voidpf opaque, voidpf stream, ZPOS64_T offset, int origin)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    if (z->writing)
    {
        int o = origin == ZLIB_FILEFUNC_SEEK_CUR ? SEEK_CUR : origin == ZLIB_FILEFUNC_SEEK_END ? SEEK_END : SEEK_SET;
        return FSEEKO_FUNC(z->f, (long long)offset, o) == 0 ? 0 : -1;
    }
    switch (origin)
    {
    case ZLIB_FILEFUNC_SEEK_SET:
        z->pos = offset;
        return 0;
    case ZLIB_FILEFUNC_SEEK_CUR:
        z->pos += offset;
        return 0;
    case ZLIB_FILEFUNC_SEEK_END:
        if (z->size == (ZPOS64_T)-1)
        {
            int bad;
            mutexLock(&z->m);   /* the reader thread may be using f */
            while (z->pState == NXZ_READING)
                condvarWait(&z->cv, &z->m);
            bad = FSEEKO_FUNC(z->f, 0, SEEK_END) != 0;
            if (!bad)
                z->size = (ZPOS64_T)FTELLO_FUNC(z->f);
            mutexUnlock(&z->m);
            if (bad)
                return -1;
        }
        z->pos = z->size + offset;
        return 0;
    default:
        return -1;
    }
}

static long ZCALLBACK nxz_tell (voidpf opaque, voidpf stream)
{
    return (long)nxz_tell64(opaque, stream);
}

static long ZCALLBACK nxz_seek (voidpf opaque, voidpf stream, uLong offset, int origin)
{
    /* minizip's 32-bit callers pass a negative offset as a large uLong */
    return nxz_seek64(opaque, stream, (ZPOS64_T)(long long)(long)offset, origin);
}

static int ZCALLBACK nxz_close (voidpf opaque, voidpf stream)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    int ret;
    if (nxzThreadState > 0)
    {
        /* off the queue, and out of the thread's hands */
        int i, j;
        mutexLock(&nxzQueueLock);
        for (i = j = 0; i < nxzQueued; i++)
            if (nxzQueue[i] != z)
                nxzQueue[j++] = nxzQueue[i];
        nxzQueued = j;
        z->queued = 0;
        while (nxzCurrent == z)
            condvarWait(&nxzQueueCv, &nxzQueueLock);
        mutexUnlock(&nxzQueueLock);
    }
    ret = fclose(z->f);
    free(z->buf);
    free(z->pbuf);
    free(z);
    return ret;
}

static int ZCALLBACK nxz_error (voidpf opaque, voidpf stream)
{
    nxzfile_t *z = (nxzfile_t *)stream;
    return z->err || ferror(z->f);
}
#endif

void fill_fopen_filefunc (pzlib_filefunc_def)
  zlib_filefunc_def* pzlib_filefunc_def;
{
#ifdef __SWITCH__
    pzlib_filefunc_def->zopen_file = nxz_open;
    pzlib_filefunc_def->zread_file = nxz_read;
    pzlib_filefunc_def->zwrite_file = nxz_write;
    pzlib_filefunc_def->ztell_file = nxz_tell;
    pzlib_filefunc_def->zseek_file = nxz_seek;
    pzlib_filefunc_def->zclose_file = nxz_close;
    pzlib_filefunc_def->zerror_file = nxz_error;
    pzlib_filefunc_def->opaque = NULL;
    return;
#endif
    pzlib_filefunc_def->zopen_file = fopen_file_func;
    pzlib_filefunc_def->zread_file = fread_file_func;
    pzlib_filefunc_def->zwrite_file = fwrite_file_func;
    pzlib_filefunc_def->ztell_file = ftell_file_func;
    pzlib_filefunc_def->zseek_file = fseek_file_func;
    pzlib_filefunc_def->zclose_file = fclose_file_func;
    pzlib_filefunc_def->zerror_file = ferror_file_func;
    pzlib_filefunc_def->opaque = NULL;
}

void fill_fopen64_filefunc (zlib_filefunc64_def*  pzlib_filefunc_def)
{
#ifdef __SWITCH__
    pzlib_filefunc_def->zopen64_file = nxz_open64;
    pzlib_filefunc_def->zread_file = nxz_read;
    pzlib_filefunc_def->zwrite_file = nxz_write;
    pzlib_filefunc_def->ztell64_file = nxz_tell64;
    pzlib_filefunc_def->zseek64_file = nxz_seek64;
    pzlib_filefunc_def->zclose_file = nxz_close;
    pzlib_filefunc_def->zerror_file = nxz_error;
    pzlib_filefunc_def->opaque = NULL;
    return;
#endif
    pzlib_filefunc_def->zopen64_file = fopen64_file_func;
    pzlib_filefunc_def->zread_file = fread_file_func;
    pzlib_filefunc_def->zwrite_file = fwrite_file_func;
    pzlib_filefunc_def->ztell64_file = ftell64_file_func;
    pzlib_filefunc_def->zseek64_file = fseek64_file_func;
    pzlib_filefunc_def->zclose_file = fclose_file_func;
    pzlib_filefunc_def->zerror_file = ferror_file_func;
    pzlib_filefunc_def->opaque = NULL;
}
