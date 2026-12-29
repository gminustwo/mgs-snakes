#ifndef LIB_VORBISFILE_H
#define LIB_VORBISFILE_H

#include "Lib/Vorbis.h"

/* ivorbisfile.h, a part of Xiph's Tremor, the fixed point Vorbis decoder of 2003: opening, seeking and decoding a whole file.
 *
 * THIS FILE IS PART OF THE OggVorbis 'TREMOR' CODEC SOURCE CODE.
 * USE, DISTRIBUTION AND REPRODUCTION OF THIS LIBRARY SOURCE IS GOVERNED BY A BSD-STYLE SOURCE LICENSE INCLUDED WITH THIS SOURCE:
 * THE NOTICE IN Lib/Ogg.h. PLEASE READ THESE TERMS BEFORE DISTRIBUTING.
 * THE OggVorbis 'TREMOR' SOURCE CODE IS (C) COPYRIGHT 1994-2002 BY THE Xiph.Org FOUNDATION http://www.xiph.org/
 * Altered for this project: only what the game has.
 */

#define CHUNKSIZE 1024

typedef struct {
  u32    (*read_func)  (void *ptr, u32 size, u32 nmemb, void *datasource);
  int    (*seek_func)  (void *datasource, ogg_int64_t offset, int whence);
  int    (*close_func) (void *datasource);
  long   (*tell_func)  (void *datasource);
} ov_callbacks;

#define  NOTOPEN   0
#define  PARTOPEN  1
#define  OPENED    2
#define  STREAMSET 3
#define  INITSET   4

typedef struct OggVorbis_File {
  void            *datasource; /* Pointer to a FILE *, etc. */
  int              seekable;
  ogg_int64_t      offset;
  ogg_int64_t      end;
  ogg_sync_state   *oy;

  /* If the FILE handle isn't seekable (eg, a pipe), only the current
     stream appears */
  int              links;
  ogg_int64_t     *offsets;
  ogg_int64_t     *dataoffsets;
  ogg_uint32_t    *serialnos;
  ogg_int64_t     *pcmlengths;
  vorbis_info     *vi;
  vorbis_comment  *vc;

  /* Decoding working state local storage */
  ogg_int64_t      pcm_offset;
  int              ready_state;
  ogg_uint32_t     current_serialno;
  int              current_link;

  ogg_int64_t      bittrack;
  ogg_int64_t      samptrack;

  ogg_stream_state *os; /* take physical pages, weld into a logical
                          stream of packets */
  vorbis_dsp_state vd; /* central working state for the packet->PCM decoder */
  vorbis_block     vb; /* local working space for packet->PCM decode */

  ov_callbacks callbacks;

} OggVorbis_File;
CHECK_SIZEOF(OggVorbis_File, 0x128);
CHECK_OFFSETOF(OggVorbis_File, os, 0x60);

extern int ov_clear(OggVorbis_File *vf);
extern int ov_open(void *f,OggVorbis_File *vf,char *initial,long ibytes);
extern int ov_open_callbacks(void *datasource, OggVorbis_File *vf,
                char *initial, long ibytes, ov_callbacks callbacks);
extern ogg_int64_t ov_pcm_total(OggVorbis_File *vf,int i);
extern int ov_raw_seek(OggVorbis_File *vf,ogg_int64_t pos);
extern vorbis_info *ov_info(OggVorbis_File *vf,int link);
extern vorbis_comment *ov_comment(OggVorbis_File *vf,int link);
extern long ov_read(OggVorbis_File *vf,char *left,char *right,int length,
                    int *bitstream);

/* The game's callbacks, in Sound/sd_ogg.c: datasource is an OggPlay. */
u32 OggReadBytes(void *ptr, u32 size, u32 nmemb, void *datasource);
int OggCloseBytes(void *datasource);
long OggTellBytes(void *datasource);

#endif
