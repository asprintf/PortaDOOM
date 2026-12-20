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
/* $Log:$ */
/* */
/* DESCRIPTION: */
/*        Endianess handling, swapping 16bit and 32bit. */
/* */
/*----------------------------------------------------------------------------- */


#include "doom_config.h"

#include "m_swap.h"


unsigned short doom_read_u16_le(const void* p)
{
    const unsigned char* b = (const unsigned char*)p;
    return (unsigned short)((unsigned short)b[0] | ((unsigned short)b[1] << 8));
}

short doom_read_i16_le(const void* p)
{
    unsigned short u = doom_read_u16_le(p);
    return (u & 0x8000U) ? (short)((int)u - 65536) : (short)u;
}

unsigned int doom_read_u32_le(const void* p)
{
    const unsigned char* b = (const unsigned char*)p;
    return ((unsigned int)b[0])
         | ((unsigned int)b[1] << 8)
         | ((unsigned int)b[2] << 16)
         | ((unsigned int)b[3] << 24);
}

int doom_read_i32_le(const void* p)
{
    unsigned int u = doom_read_u32_le(p);
    return (u & 0x80000000UL) ? (int)(-(int)(~u) - 1) : (int)u;
}

void doom_write_u16_le(void* p, unsigned short v)
{
    unsigned char* b = (unsigned char*)p;
    b[0] = (unsigned char)(v & 0xFFU);
    b[1] = (unsigned char)((v >> 8) & 0xFFU);
}

void doom_write_u32_le(void* p, unsigned int v)
{
    unsigned char* b = (unsigned char*)p;
    b[0] = (unsigned char)(v & 0xFFU);
    b[1] = (unsigned char)((v >> 8) & 0xFFU);
    b[2] = (unsigned char)((v >> 16) & 0xFFU);
    b[3] = (unsigned char)((v >> 24) & 0xFFU);
}
