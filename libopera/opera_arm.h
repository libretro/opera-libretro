/*
  www.freedo.org
  The first working 3DO multiplayer emulator.

  The FreeDO licensed under modified GNU LGPL, with following notes:

  *   The owners and original authors of the FreeDO have full right to
  *   develop closed source derivative work.

  *   Any non-commercial uses of the FreeDO sources or any knowledge
  *   obtained by studying or reverse engineering of the sources, or
  *   any other material published by FreeDO have to be accompanied
  *   with full credits.

  *   Any commercial uses of FreeDO sources or any knowledge obtained
  *   by studying or reverse engineering of the sources, or any other
  *   material published by FreeDO is strictly forbidden without
  *   owners approval.

  The above notes are taking precedence over GNU LGPL in conflicting
  situations.

  Project authors:
  *  Alexander Troosh
  *  Maxim Grishin
  *  Allen Wright
  *  John Sammons
  *  Felix Lazarev
*/

#ifndef LIBOPERA_ARM_H_INCLUDED
#define LIBOPERA_ARM_H_INCLUDED

#include <stdint.h>

#include "extern_c.h"

EXTERN_C_BEGIN

/* ARM execution time in 20.12 CPU cycles. */
#define OPERA_ARM_CYCLE_SHIFT 12
#define OPERA_ARM_CYCLE_ONE   (1 << OPERA_ARM_CYCLE_SHIFT)

int32_t  opera_arm_execute(void);
void     opera_arm_init(void);
void     opera_arm_soft_reset(void);
void     opera_arm_destroy(void);
void     opera_arm_sync_memory_map(void);

void     opera_io_write(const uint32_t addr_, const uint32_t val_);

uint32_t opera_arm_state_size(void);
uint32_t opera_arm_state_size_v1(void);
uint32_t opera_arm_state_save(void *buf_);
uint32_t opera_arm_state_load(void const *buf_, uint32_t size_);
uint32_t opera_arm_state_load_v1(void const *buf_, uint32_t size_);

void     opera_arm_swi_hle_set(const int hle);
int      opera_arm_swi_hle_get(void);

EXTERN_C_END

#endif /* LIBOPERA_ARM_H_INCLUDED */
