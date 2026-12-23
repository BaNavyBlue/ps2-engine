#ifndef PS2_EXTRACT_EXSHEETS_H
#define PS2_EXTRACT_EXSHEETS_H

/* (build 189) The cartridge's art by name, for the C steps:
 * tools/disasm_art.py's DisasmArt, of its blocks those a step asks for by
 * name -- the disassembly's art/<stem>.bin files and the inline labels'
 * (the levels' and the level sprites' ex_pictures.c reads itself). A sheet
 * is a block's tiles padded to a grid, read from the cartridge image. */

#include "extract.h"

typedef struct {
    u8  *px;        /* count tiles of 64 indices, row by row */
    int  count;     /* the grid's tiles, padding included */
    int  tiles;     /* (build 198) the art's own, before the padding */
    int  across;
    int  rows;
} ExSheet;

typedef struct ExSheets ExSheets;

/* DisasmArt.index: every sheet name, a stop on two sources for one. */
ExSheets      *ex_sheets(Extract *x);
/* DisasmArt.sheet, a stop for a name it has not. */
const ExSheet *ex_sheet(ExSheets *s, const char *name);

#endif /* PS2_EXTRACT_EXSHEETS_H */
