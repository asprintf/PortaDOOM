/* Emacs style mode select   -*- C++ -*-  */
/*----------------------------------------------------------------------------- */
/* */
/* $Id:$ */
/* */
/* Copyright (C) 1993-1996 by id Software, Inc. */
/* */
/* This source is available for distribution and/or modification */
/* only under the terms of the DOOM Source Code License as */
/* published by id Software. All rights reserved. */
/* */
/* The source is distributed in the hope that it will be useful, */
/* but WITHOUT ANY WARRANTY; without even the implied warranty of */
/* FITNESS FOR A PARTICULAR PURPOSE. See the DOOM Source Code License */
/* for more details. */
/* */
/* DESCRIPTION: */
/*        Endianess handling, swapping 16bit and 32bit. */
/* */
/*----------------------------------------------------------------------------- */

#ifndef __M_SWAP__
#define __M_SWAP__


/* Endian-neutral little-endian readers and writers. */
/* WAD files are stored little endian. */
short doom_read_i16_le(const void* p);
unsigned short doom_read_u16_le(const void* p);
int doom_read_i32_le(const void* p);
unsigned int doom_read_u32_le(const void* p);
void doom_write_u16_le(void* p, unsigned short v);
void doom_write_u32_le(void* p, unsigned int v);

#define SHORT(x) doom_read_i16_le(&(x))
#define LONG(x)  doom_read_i32_le(&(x))


#endif

/*----------------------------------------------------------------------------- */
/* */
/* $Log:$ */
/* */
/*----------------------------------------------------------------------------- */
