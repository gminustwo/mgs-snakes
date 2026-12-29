#include "Lib/Vorbis.h"

/* THIS FILE IS PART OF THE OggVorbis 'TREMOR' CODEC SOURCE CODE (C) COPYRIGHT 1994-2002 BY THE Xiph.Org FOUNDATION http://www.xiph.org/
   Altered for this project; license and notice: Lib/Ogg.h */

/* registry for floor, res backends and channel mappings */

vorbis_func_floor     *_floor_P[]={
  &floor0_exportbundle,
  &floor1_exportbundle,
};

vorbis_func_residue   *_residue_P[]={
  &residue0_exportbundle,
  &residue1_exportbundle,
  &residue2_exportbundle,
};

vorbis_func_mapping   *_mapping_P[]={
  &mapping0_exportbundle,
};
