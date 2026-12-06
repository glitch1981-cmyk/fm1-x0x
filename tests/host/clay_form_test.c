/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include "clay_form.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL: %s\n",#x); return 1; } } while(0)
int main(void)
{
 uint32_t i;
 CHECK(clay_form_step(0,0)==0);
 CHECK(clay_form_step(1u<<16,0)==16);
 CHECK(clay_form_step(0,6)==0);
 CHECK(clay_form_step(4u<<16,6)==1);
 CHECK(clay_form_step(0,7)==0);
 CHECK(clay_form_step(8u<<16,7)==1);
 CHECK(clay_form_euclid(0,0,1,0)==0);
 for(i=0;i<26;i++){
  uint32_t s;
  for(s=0;s<4096;s++)
   CHECK(clay_form_euclid(i,s,1234,2)==0 || clay_form_euclid(i,s,1234,2)==1);
 }
 for(i=0;i<4096;i++) CHECK(clay_form_hash(i)==clay_form_hash(i));
 puts("CLAY original Euclid and 25-grid timing primitives: OK");
 return 0;
}
