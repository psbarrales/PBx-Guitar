#pragma once
#include "flow.h"
uint32_t dl_encode(const PbxBank *,const PbxFrame *,uint32_t,uint8_t *,uint32_t);
uint32_t dl_decode(PbxBank *,const uint8_t *,uint32_t);
uint32_t dl_post(PbxBank *,const uint8_t *,uint32_t);
uint32_t dl_change(PbxState *);
unsigned dl_stage(PbxState *,unsigned);
uint32_t dl_verify(PbxState *);
void dl_seed(PbxState *);
uint32_t dl_legacy(PbxState *,uint32_t,uint32_t,uint32_t,uint32_t,uint8_t);
uint32_t w_request(PbxState *,uint32_t,uint32_t,uint32_t,uint32_t,uint8_t);
uint32_t dl_event(const gp50_ctx *,const gp50_event *);
uint32_t dl_save(const gp50_ctx *,uint8_t *,uint32_t);
uint32_t dl_get(const gp50_ctx *,uint8_t *,uint32_t);
uint32_t dl_set(const gp50_ctx *,const uint8_t *,uint32_t);
