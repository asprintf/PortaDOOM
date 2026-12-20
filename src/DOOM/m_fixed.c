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
/*        Fixed point implementation. */
/* */
/*----------------------------------------------------------------------------- */


#include "doom_config.h"

#include "stdlib.h"
#include "doomtype.h"
#include "i_system.h"
#include "m_fixed.h"


fixed_t FixedMul(fixed_t a, fixed_t b)
{
    int neg;
    unsigned long ua, ub, ah, al, bh, bl, res;

    neg = (a < 0) ^ (b < 0);
    ua = a < 0 ? (unsigned long)(-(a + 1)) + 1UL : (unsigned long)a;
    ub = b < 0 ? (unsigned long)(-(b + 1)) + 1UL : (unsigned long)b;

    ah = ua >> 16;
    al = ua & 0xFFFFUL;
    bh = ub >> 16;
    bl = ub & 0xFFFFUL;

    res = ((ah * bh) << 16) + (ah * bl) + (al * bh) + ((al * bl) >> 16);
    if (neg)
        return -(fixed_t)res;
    return (fixed_t)res;
}


/* */
/* FixedDiv, C version. */
/* */
fixed_t FixedDiv(fixed_t a, fixed_t b)
{
    if ((doom_abs(a) >> 14) >= doom_abs(b))
        return (a ^ b) < 0 ? DOOM_MININT : DOOM_MAXINT;
    return FixedDiv2(a, b);
}


fixed_t FixedDiv2(fixed_t a, fixed_t b)
{
    double c;

    c = ((double)a) / ((double)b) * FRACUNIT;

    if (c >= 2147483648.0 || c < -2147483648.0)
        I_Error("Error: FixedDiv: divide by zero");
    return (fixed_t)c;
}
