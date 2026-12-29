#include "Lib/SkStuff.h"

/* What a stream does with the decoder. The message of OggNew's memory names the file: skstuff.c, line 271. */

OggVorbis_File* OggNew(void) {
    return (OggVorbis_File*)SoundAlloc(sizeof(OggVorbis_File), "skstuff.c", 271, 1);
}

s32 OggOpen(void* stream, OggVorbis_File* file) {
    if (ov_open(stream, file, NULL, 0) < 0) {
        return -1;
    }
    return 0;
}

s32 OggRead(OggVorbis_File* file, char* left, char* right, s32 bytes, s32* link) {
    return ov_read(file, left, right, bytes, link);
}

s32 OggClose(OggVorbis_File* file) {
    ov_clear(file);
    return 0;
}

/* The decoder's example prints the comments and the format here; what is left of it only looks at them. */
void OggReadComments(void* stream) {
    OggVorbis_File* file = (OggVorbis_File*)stream;
    char** comment = ov_comment(file, -1)->user_comments;
    ov_info(file, -1);
    while (*comment != NULL) {
        ++comment;
    }
}

s32 OggGetFormat(OggVorbis_File* file, s32* channels) {
    vorbis_info* info = ov_info(file, -1);
    if (channels != NULL) {
        *channels = info->channels;
    }
    return info->rate;
}
