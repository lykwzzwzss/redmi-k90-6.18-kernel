/* ==== FUNC mca_adsp_glink_write_prop @ 001005d4 size=472 ==== */

int mca_adsp_glink_write_prop(undefined4 param_1,void *param_2,uint param_3)

{
  long lVar1;
  long lVar2;
  int iVar3;
  undefined8 local_16c;
  undefined4 local_164;
  undefined4 local_160;
  int iStack_15c;
  undefined8 local_158;
  undefined8 uStack_150;
  undefined8 local_148;
  undefined8 uStack_140;
  undefined8 local_138;
  undefined8 uStack_130;
  undefined8 local_128;
  undefined8 uStack_120;
  undefined8 local_118;
  undefined8 uStack_110;
  undefined8 local_108;
  undefined8 uStack_100;
  undefined8 local_f8;
  undefined8 uStack_f0;
  undefined8 local_e8;
  undefined8 local_e0;
  undefined8 local_d8;
  undefined8 local_d0;
  undefined8 local_c8;
  undefined8 local_c0;
  undefined8 local_b8;
  undefined8 local_b0;
  undefined8 local_a8;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  undefined8 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  undefined8 local_68;
  undefined8 uStack_60;
  long local_58;
  
  lVar2 = g_mca_adsp_glink;
  lVar1 = sp_el0;
  iVar3 = -1;
  local_58 = *(long *)(lVar1 + 0x620);
  local_68 = 0;
  uStack_60 = 0;
  local_70 = 0;
  local_78 = 0;
  local_80 = 0;
  local_88 = 0;
  local_90 = 0;
  local_98 = 0;
  local_a0 = 0;
  local_a8 = 0;
  local_b0 = 0;
  local_b8 = 0;
  local_c0 = 0;
  local_c8 = 0;
  local_d0 = 0;
  local_d8 = 0;
  local_e0 = 0;
  local_e8 = 0;
  local_f8 = 0;
  uStack_f0 = 0;
  local_108 = 0;
  uStack_100 = 0;
  local_118 = 0;
  uStack_110 = 0;
  local_128 = 0;
  uStack_120 = 0;
  local_138 = 0;
  uStack_130 = 0;
  local_148 = 0;
  uStack_140 = 0;
  local_158 = 0;
  uStack_150 = 0;
  if (((param_2 != (void *)0x0) && (param_3 < 0x100)) && (g_mca_adsp_glink != 0)) {
    lVar1 = g_mca_adsp_glink + 0x18;
    mutex_lock(lVar1);
    iStack_15c = *(int *)(lVar2 + 0xd8) + 1;
    local_16c = 0x10000800a;
    *(int *)(lVar2 + 0xd8) = iStack_15c;
    local_164 = 2;
    local_160 = param_1;
    memcpy(&local_158,param_2,(long)(int)param_3);
    if (*(int *)(lVar2 + 0x68) == 0) {
      __mca_log_err("[mca_adsp_glink]%s:%d glink state is down\n","mca_adsp_glink_write",0x6a);
      iVar3 = -0x6b;
    }
    else {
      *(undefined4 *)(lVar2 + 0x48) = 0;
      *(undefined4 *)(lVar2 + 0xd0) = param_1;
      iVar3 = pmic_glink_write(*(undefined8 *)(lVar2 + 8),&local_16c,0x114);
      if (iVar3 == 0) {
        iVar3 = wait_for_completion_timeout((undefined4 *)(lVar2 + 0x48),0xfa);
        if (iVar3 == 0) {
          __mca_log_err("[mca_adsp_glink]%s:%d timed out sending message, prop_id: %d\n",
                        "mca_adsp_glink_write",0x75,*(undefined4 *)(lVar2 + 0xd0));
          iVar3 = -0x6e;
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
        }
        else {
          iVar3 = *(int *)(lVar2 + 0xd4);
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
        }
      }
    }
    mutex_unlock(lVar1);
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC mca_adsp_glink_read_prop @ 001007b4 size=556 ==== */

int mca_adsp_glink_read_prop(undefined4 param_1,void *param_2,uint param_3)

{
  long lVar1;
  long lVar2;
  int iVar3;
  undefined8 local_16c;
  undefined4 local_164;
  undefined4 local_160;
  int iStack_15c;
  undefined8 local_158;
  undefined8 uStack_150;
  undefined8 local_148;
  undefined8 uStack_140;
  undefined8 local_138;
  undefined8 uStack_130;
  undefined8 local_128;
  undefined8 uStack_120;
  undefined8 local_118;
  undefined8 uStack_110;
  undefined8 local_108;
  undefined8 uStack_100;
  undefined8 local_f8;
  undefined8 uStack_f0;
  undefined8 local_e8;
  undefined8 local_e0;
  undefined8 local_d8;
  undefined8 local_d0;
  undefined8 local_c8;
  undefined8 local_c0;
  undefined8 local_b8;
  undefined8 local_b0;
  undefined8 local_a8;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  undefined8 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  undefined8 local_68;
  undefined8 uStack_60;
  long local_58;
  
  lVar2 = g_mca_adsp_glink;
  lVar1 = sp_el0;
  iVar3 = -1;
  local_58 = *(long *)(lVar1 + 0x620);
  local_68 = 0;
  uStack_60 = 0;
  local_70 = 0;
  local_78 = 0;
  local_80 = 0;
  local_88 = 0;
  local_90 = 0;
  local_98 = 0;
  local_a0 = 0;
  local_a8 = 0;
  local_b0 = 0;
  local_b8 = 0;
  local_c0 = 0;
  local_c8 = 0;
  local_d0 = 0;
  local_d8 = 0;
  local_e0 = 0;
  local_e8 = 0;
  local_f8 = 0;
  uStack_f0 = 0;
  local_108 = 0;
  uStack_100 = 0;
  local_118 = 0;
  uStack_110 = 0;
  local_128 = 0;
  uStack_120 = 0;
  local_138 = 0;
  uStack_130 = 0;
  local_148 = 0;
  uStack_140 = 0;
  local_158 = 0;
  uStack_150 = 0;
  if (((param_2 != (void *)0x0) && (param_3 < 0x100)) && (g_mca_adsp_glink != 0)) {
    lVar1 = g_mca_adsp_glink + 0x18;
    mutex_lock(lVar1);
    iStack_15c = *(int *)(lVar2 + 0xd8) + 1;
    local_16c = 0x10000800a;
    *(int *)(lVar2 + 0xd8) = iStack_15c;
    local_164 = 1;
    local_160 = param_1;
    if (*(int *)(lVar2 + 0x68) == 0) {
      __mca_log_err("[mca_adsp_glink]%s:%d glink state is down\n","mca_adsp_glink_write",0x6a);
      iVar3 = -0x6b;
    }
    else {
      *(undefined4 *)(lVar2 + 0x48) = 0;
      *(undefined4 *)(lVar2 + 0xd0) = param_1;
      iVar3 = pmic_glink_write(*(undefined8 *)(lVar2 + 8),&local_16c,0x114);
      if (iVar3 == 0) {
        iVar3 = wait_for_completion_timeout((undefined4 *)(lVar2 + 0x48),0xfa);
        if (iVar3 == 0) {
          __mca_log_err("[mca_adsp_glink]%s:%d timed out sending message, prop_id: %d\n",
                        "mca_adsp_glink_write",0x75,*(undefined4 *)(lVar2 + 0xd0));
          iVar3 = -0x6e;
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
        }
        else {
          iVar3 = *(int *)(lVar2 + 0xd4);
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
          if (iVar3 == 0) {
            memcpy(param_2,(void *)(lVar2 + 0xdc),(long)(int)param_3);
            *(undefined8 *)(lVar2 + 0xdc) = 0;
            *(undefined8 *)(lVar2 + 0xe4) = 0;
            *(undefined8 *)(lVar2 + 0xec) = 0;
            *(undefined8 *)(lVar2 + 0xf4) = 0;
            *(undefined8 *)(lVar2 + 0xfc) = 0;
            *(undefined8 *)(lVar2 + 0x104) = 0;
            *(undefined8 *)(lVar2 + 0x10c) = 0;
            *(undefined8 *)(lVar2 + 0x114) = 0;
            *(undefined8 *)(lVar2 + 0x11c) = 0;
            *(undefined8 *)(lVar2 + 0x124) = 0;
            *(undefined8 *)(lVar2 + 300) = 0;
            *(undefined8 *)(lVar2 + 0x134) = 0;
            *(undefined8 *)(lVar2 + 0x13c) = 0;
            *(undefined8 *)(lVar2 + 0x144) = 0;
            *(undefined8 *)(lVar2 + 0x14c) = 0;
            *(undefined8 *)(lVar2 + 0x154) = 0;
            *(undefined8 *)(lVar2 + 0x15c) = 0;
            *(undefined8 *)(lVar2 + 0x164) = 0;
            *(undefined8 *)(lVar2 + 0x16c) = 0;
            *(undefined8 *)(lVar2 + 0x174) = 0;
            *(undefined8 *)(lVar2 + 0x17c) = 0;
            *(undefined8 *)(lVar2 + 0x184) = 0;
            *(undefined8 *)(lVar2 + 0x18c) = 0;
            *(undefined8 *)(lVar2 + 0x194) = 0;
            *(undefined8 *)(lVar2 + 0x19c) = 0;
            *(undefined8 *)(lVar2 + 0x1a4) = 0;
            *(undefined8 *)(lVar2 + 0x1ac) = 0;
            *(undefined8 *)(lVar2 + 0x1b4) = 0;
            *(undefined8 *)(lVar2 + 0x1bc) = 0;
            *(undefined8 *)(lVar2 + 0x1c4) = 0;
            *(undefined8 *)(lVar2 + 0x1cc) = 0;
            *(undefined8 *)(lVar2 + 0x1d4) = 0;
          }
        }
      }
    }
    mutex_unlock(lVar1);
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC mca_adsp_glink_qbg_write_prop @ 001009e8 size=472 ==== */

int mca_adsp_glink_qbg_write_prop(undefined4 param_1,void *param_2,uint param_3)

{
  long lVar1;
  long lVar2;
  int iVar3;
  undefined8 local_16c;
  undefined4 local_164;
  undefined4 local_160;
  int iStack_15c;
  undefined8 local_158;
  undefined8 uStack_150;
  undefined8 local_148;
  undefined8 uStack_140;
  undefined8 local_138;
  undefined8 uStack_130;
  undefined8 local_128;
  undefined8 uStack_120;
  undefined8 local_118;
  undefined8 uStack_110;
  undefined8 local_108;
  undefined8 uStack_100;
  undefined8 local_f8;
  undefined8 uStack_f0;
  undefined8 local_e8;
  undefined8 local_e0;
  undefined8 local_d8;
  undefined8 local_d0;
  undefined8 local_c8;
  undefined8 local_c0;
  undefined8 local_b8;
  undefined8 local_b0;
  undefined8 local_a8;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  undefined8 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  undefined8 local_68;
  undefined8 uStack_60;
  long local_58;
  
  lVar2 = g_mca_adsp_glink;
  lVar1 = sp_el0;
  iVar3 = -1;
  local_58 = *(long *)(lVar1 + 0x620);
  local_68 = 0;
  uStack_60 = 0;
  local_70 = 0;
  local_78 = 0;
  local_80 = 0;
  local_88 = 0;
  local_90 = 0;
  local_98 = 0;
  local_a0 = 0;
  local_a8 = 0;
  local_b0 = 0;
  local_b8 = 0;
  local_c0 = 0;
  local_c8 = 0;
  local_d0 = 0;
  local_d8 = 0;
  local_e0 = 0;
  local_e8 = 0;
  local_f8 = 0;
  uStack_f0 = 0;
  local_108 = 0;
  uStack_100 = 0;
  local_118 = 0;
  uStack_110 = 0;
  local_128 = 0;
  uStack_120 = 0;
  local_138 = 0;
  uStack_130 = 0;
  local_148 = 0;
  uStack_140 = 0;
  local_158 = 0;
  uStack_150 = 0;
  if (((param_2 != (void *)0x0) && (param_3 < 0x100)) && (g_mca_adsp_glink != 0)) {
    lVar1 = g_mca_adsp_glink + 0x18;
    mutex_lock(lVar1);
    iStack_15c = *(int *)(lVar2 + 0xd8) + 1;
    local_16c = 0x100008009;
    *(int *)(lVar2 + 0xd8) = iStack_15c;
    local_164 = 2;
    local_160 = param_1;
    memcpy(&local_158,param_2,(long)(int)param_3);
    if (*(int *)(lVar2 + 0x68) == 0) {
      __mca_log_err("[mca_adsp_glink]%s:%d glink state is down\n","mca_adsp_glink_write",0x6a);
      iVar3 = -0x6b;
    }
    else {
      *(undefined4 *)(lVar2 + 0x48) = 0;
      *(undefined4 *)(lVar2 + 0xd0) = param_1;
      iVar3 = pmic_glink_write(*(undefined8 *)(lVar2 + 8),&local_16c,0x114);
      if (iVar3 == 0) {
        iVar3 = wait_for_completion_timeout((undefined4 *)(lVar2 + 0x48),0xfa);
        if (iVar3 == 0) {
          __mca_log_err("[mca_adsp_glink]%s:%d timed out sending message, prop_id: %d\n",
                        "mca_adsp_glink_write",0x75,*(undefined4 *)(lVar2 + 0xd0));
          iVar3 = -0x6e;
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
        }
        else {
          iVar3 = *(int *)(lVar2 + 0xd4);
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
        }
      }
    }
    mutex_unlock(lVar1);
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC mca_adsp_glink_qbg_read_prop @ 00100bc8 size=556 ==== */

int mca_adsp_glink_qbg_read_prop(undefined4 param_1,void *param_2,uint param_3)

{
  long lVar1;
  long lVar2;
  int iVar3;
  undefined8 local_16c;
  undefined4 local_164;
  undefined4 local_160;
  int iStack_15c;
  undefined8 local_158;
  undefined8 uStack_150;
  undefined8 local_148;
  undefined8 uStack_140;
  undefined8 local_138;
  undefined8 uStack_130;
  undefined8 local_128;
  undefined8 uStack_120;
  undefined8 local_118;
  undefined8 uStack_110;
  undefined8 local_108;
  undefined8 uStack_100;
  undefined8 local_f8;
  undefined8 uStack_f0;
  undefined8 local_e8;
  undefined8 local_e0;
  undefined8 local_d8;
  undefined8 local_d0;
  undefined8 local_c8;
  undefined8 local_c0;
  undefined8 local_b8;
  undefined8 local_b0;
  undefined8 local_a8;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  undefined8 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  undefined8 local_68;
  undefined8 uStack_60;
  long local_58;
  
  lVar2 = g_mca_adsp_glink;
  lVar1 = sp_el0;
  iVar3 = -1;
  local_58 = *(long *)(lVar1 + 0x620);
  local_68 = 0;
  uStack_60 = 0;
  local_70 = 0;
  local_78 = 0;
  local_80 = 0;
  local_88 = 0;
  local_90 = 0;
  local_98 = 0;
  local_a0 = 0;
  local_a8 = 0;
  local_b0 = 0;
  local_b8 = 0;
  local_c0 = 0;
  local_c8 = 0;
  local_d0 = 0;
  local_d8 = 0;
  local_e0 = 0;
  local_e8 = 0;
  local_f8 = 0;
  uStack_f0 = 0;
  local_108 = 0;
  uStack_100 = 0;
  local_118 = 0;
  uStack_110 = 0;
  local_128 = 0;
  uStack_120 = 0;
  local_138 = 0;
  uStack_130 = 0;
  local_148 = 0;
  uStack_140 = 0;
  local_158 = 0;
  uStack_150 = 0;
  if (((param_2 != (void *)0x0) && (param_3 < 0x100)) && (g_mca_adsp_glink != 0)) {
    lVar1 = g_mca_adsp_glink + 0x18;
    mutex_lock(lVar1);
    iStack_15c = *(int *)(lVar2 + 0xd8) + 1;
    local_16c = 0x100008009;
    *(int *)(lVar2 + 0xd8) = iStack_15c;
    local_164 = 1;
    local_160 = param_1;
    if (*(int *)(lVar2 + 0x68) == 0) {
      __mca_log_err("[mca_adsp_glink]%s:%d glink state is down\n","mca_adsp_glink_write",0x6a);
      iVar3 = -0x6b;
    }
    else {
      *(undefined4 *)(lVar2 + 0x48) = 0;
      *(undefined4 *)(lVar2 + 0xd0) = param_1;
      iVar3 = pmic_glink_write(*(undefined8 *)(lVar2 + 8),&local_16c,0x114);
      if (iVar3 == 0) {
        iVar3 = wait_for_completion_timeout((undefined4 *)(lVar2 + 0x48),0xfa);
        if (iVar3 == 0) {
          __mca_log_err("[mca_adsp_glink]%s:%d timed out sending message, prop_id: %d\n",
                        "mca_adsp_glink_write",0x75,*(undefined4 *)(lVar2 + 0xd0));
          iVar3 = -0x6e;
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
        }
        else {
          iVar3 = *(int *)(lVar2 + 0xd4);
          *(undefined8 *)(lVar2 + 0xd0) = 0xffffffff;
          if (iVar3 == 0) {
            memcpy(param_2,(void *)(lVar2 + 0xdc),(long)(int)param_3);
            *(undefined8 *)(lVar2 + 0xdc) = 0;
            *(undefined8 *)(lVar2 + 0xe4) = 0;
            *(undefined8 *)(lVar2 + 0xec) = 0;
            *(undefined8 *)(lVar2 + 0xf4) = 0;
            *(undefined8 *)(lVar2 + 0xfc) = 0;
            *(undefined8 *)(lVar2 + 0x104) = 0;
            *(undefined8 *)(lVar2 + 0x10c) = 0;
            *(undefined8 *)(lVar2 + 0x114) = 0;
            *(undefined8 *)(lVar2 + 0x11c) = 0;
            *(undefined8 *)(lVar2 + 0x124) = 0;
            *(undefined8 *)(lVar2 + 300) = 0;
            *(undefined8 *)(lVar2 + 0x134) = 0;
            *(undefined8 *)(lVar2 + 0x13c) = 0;
            *(undefined8 *)(lVar2 + 0x144) = 0;
            *(undefined8 *)(lVar2 + 0x14c) = 0;
            *(undefined8 *)(lVar2 + 0x154) = 0;
            *(undefined8 *)(lVar2 + 0x15c) = 0;
            *(undefined8 *)(lVar2 + 0x164) = 0;
            *(undefined8 *)(lVar2 + 0x16c) = 0;
            *(undefined8 *)(lVar2 + 0x174) = 0;
            *(undefined8 *)(lVar2 + 0x17c) = 0;
            *(undefined8 *)(lVar2 + 0x184) = 0;
            *(undefined8 *)(lVar2 + 0x18c) = 0;
            *(undefined8 *)(lVar2 + 0x194) = 0;
            *(undefined8 *)(lVar2 + 0x19c) = 0;
            *(undefined8 *)(lVar2 + 0x1a4) = 0;
            *(undefined8 *)(lVar2 + 0x1ac) = 0;
            *(undefined8 *)(lVar2 + 0x1b4) = 0;
            *(undefined8 *)(lVar2 + 0x1bc) = 0;
            *(undefined8 *)(lVar2 + 0x1c4) = 0;
            *(undefined8 *)(lVar2 + 0x1cc) = 0;
            *(undefined8 *)(lVar2 + 0x1d4) = 0;
          }
        }
      }
    }
    mutex_unlock(lVar1);
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC mca_adsp_glink_resister_ops @ 00100dfc size=156 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 mca_adsp_glink_resister_ops(undefined8 param_1,undefined8 param_2)

{
  undefined8 *puVar1;
  undefined8 *puVar2;
  undefined8 uVar3;
  
  puVar2 = (undefined8 *)kmalloc_trace(_DAT_001030a8,0xcc0,0x20);
  if (puVar2 == (undefined8 *)0x0) {
    uVar3 = 0xfffffff4;
  }
  else {
    puVar2[2] = param_2;
    puVar2[3] = param_1;
    puVar1 = DAT_001000a0;
    if ((DAT_001000a0 == puVar2) || ((undefined **)*DAT_001000a0 != &init_completion___key)) {
      __list_add_valid_or_report(puVar2,DAT_001000a0,&init_completion___key);
      uVar3 = 0;
    }
    else {
      uVar3 = 0;
      DAT_001000a0 = puVar2;
      *puVar2 = &init_completion___key;
      puVar2[1] = puVar1;
      *puVar1 = puVar2;
    }
  }
  return uVar3;
}


/* ==== FUNC mca_adsp_glink_qbg_resister_ops @ 00100e9c size=156 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 mca_adsp_glink_qbg_resister_ops(undefined8 param_1,undefined8 param_2)

{
  undefined *puVar1;
  undefined8 *puVar2;
  undefined8 uVar3;
  
  puVar2 = (undefined8 *)kmalloc_trace(_DAT_001030a8,0xcc0,0x20);
  if (puVar2 == (undefined8 *)0x0) {
    uVar3 = 0xfffffff4;
  }
  else {
    puVar2[2] = param_2;
    puVar2[3] = param_1;
    puVar1 = PTR_g_mca_adsp_glink_qbg_ops_head_001000b0;
    if (((undefined8 *)PTR_g_mca_adsp_glink_qbg_ops_head_001000b0 == puVar2) ||
       (*(undefined ***)PTR_g_mca_adsp_glink_qbg_ops_head_001000b0 != &g_mca_adsp_glink_qbg_ops_head
       )) {
      __list_add_valid_or_report
                (puVar2,PTR_g_mca_adsp_glink_qbg_ops_head_001000b0,&g_mca_adsp_glink_qbg_ops_head);
      uVar3 = 0;
    }
    else {
      uVar3 = 0;
      PTR_g_mca_adsp_glink_qbg_ops_head_001000b0 = (undefined *)puVar2;
      *puVar2 = &g_mca_adsp_glink_qbg_ops_head;
      puVar2[1] = puVar1;
      *(undefined8 **)puVar1 = puVar2;
    }
  }
  return uVar3;
}


/* ==== FUNC mca_adsp_glink_state_cb @ 00100f3c size=216 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void mca_adsp_glink_state_cb(long param_1,int param_2)

{
  code *pcVar1;
  undefined **ppuVar2;
  
  *(int *)(param_1 + 0x68) = param_2;
  if (param_2 == 1) {
    queue_work_on(0x20,_system_wq,param_1 + 0x70);
  }
  else {
    for (ppuVar2 = (undefined **)init_completion___key; ppuVar2 != &init_completion___key;
        ppuVar2 = (undefined **)*ppuVar2) {
      pcVar1 = *(code **)ppuVar2[3];
      if (pcVar1 != (code *)0x0) {
        if (*(int *)(pcVar1 + -4) != -0x5b771404) {
                    /* WARNING: Does not return */
          pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x100fc0);
          (*pcVar1)();
        }
        (*pcVar1)(ppuVar2[2]);
      }
    }
    for (ppuVar2 = (undefined **)g_mca_adsp_glink_qbg_ops_head;
        ppuVar2 != &g_mca_adsp_glink_qbg_ops_head; ppuVar2 = (undefined **)*ppuVar2) {
      pcVar1 = *(code **)ppuVar2[3];
      if (pcVar1 != (code *)0x0) {
        if (*(int *)(pcVar1 + -4) != -0x5b771404) {
                    /* WARNING: Does not return */
          pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10100c);
          (*pcVar1)();
        }
        (*pcVar1)(ppuVar2[2]);
      }
    }
  }
  return;
}


/* ==== FUNC mca_adsp_glink_probe @ 00101018 size=488 ==== */

ulong mca_adsp_glink_probe(long param_1)

{
  long lVar1;
  long *plVar2;
  ulong uVar3;
  char *pcVar4;
  undefined8 uVar5;
  char *local_98;
  undefined8 local_90;
  long *local_88;
  code *pcStack_80;
  code *local_78;
  char *local_70;
  undefined8 local_68;
  long *local_60;
  code *pcStack_58;
  code *local_50;
  long local_48;
  
  lVar1 = sp_el0;
  local_48 = *(long *)(lVar1 + 0x620);
  local_68 = 0x800a;
  local_90 = 0x8009;
  plVar2 = (long *)devm_kmalloc(param_1 + 0x10,0x1e0,0xdc0);
  if (plVar2 == (long *)0x0) {
    uVar3 = 0xfffffff4;
    goto LAB_001011c8;
  }
  *plVar2 = param_1 + 0x10;
  *(undefined4 *)(plVar2 + 0x1a) = 0xffffffff;
  __mutex_init(plVar2 + 3,"&mca_glink_data->rw_lock",&init_completion___key);
  *(undefined4 *)(plVar2 + 9) = 0;
  __init_swait_queue_head(plVar2 + 10,"&x->wait",&init_completion___key);
  *(undefined4 *)(plVar2 + 0xd) = 1;
  local_70 = "mca_adap_glink";
  pcStack_58 = mca_adsp_glink_callback;
  local_50 = mca_adsp_glink_state_cb;
  local_60 = plVar2;
  uVar3 = pmic_glink_register_client(*plVar2,&local_70);
  plVar2[1] = uVar3;
  if (uVar3 < 0xfffffffffffff001) {
    local_98 = "mca_adap_qbg_glink";
    pcStack_80 = mca_adsp_glink_callback;
    local_78 = mca_adsp_glink_state_cb;
    local_88 = plVar2;
    uVar3 = pmic_glink_register_client(*plVar2,&local_98);
    plVar2[2] = uVar3;
    if (uVar3 < 0xfffffffffffff001) {
      plVar2[0xe] = 0xfffffffe0;
      plVar2[0xf] = (long)(plVar2 + 0xf);
      plVar2[0x10] = (long)(plVar2 + 0xf);
      plVar2[0x11] = (long)mca_adsp_glink_sync_work;
      *(long **)(param_1 + 0xa8) = plVar2;
      g_mca_adsp_glink = plVar2;
      __mca_log_err("[mca_adsp_glink]%s:%d probe ok\n","mca_adsp_glink_probe",0x1b5);
      uVar3 = 0;
      goto LAB_001011c8;
    }
    if ((int)uVar3 == -0x205) goto LAB_00101154;
    uVar3 = uVar3 & 0xffffffff;
    pcVar4 = "[mca_adsp_glink]%s:%d Error in registering with qbg_glink %d\n";
    uVar5 = 0x1ae;
  }
  else {
    if ((int)uVar3 == -0x205) {
LAB_00101154:
      uVar3 = 0xfffffdfb;
      goto LAB_001011c8;
    }
    pcVar4 = "[mca_adsp_glink]%s:%d Error in registering with pmic_glink %d\n";
    uVar5 = 0x1a1;
  }
  __mca_log_err(pcVar4,"mca_adsp_glink_probe",uVar5,uVar3 & 0xffffffff);
LAB_001011c8:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar3 & 0xffffffff;
}


/* ==== FUNC mca_adsp_glink_remove @ 00101204 size=8 ==== */

undefined8 mca_adsp_glink_remove(void)

{
  return 0;
}


/* ==== FUNC mca_adsp_glink_callback @ 00101210 size=360 ==== */

undefined8 mca_adsp_glink_callback(long param_1,int *param_2,long param_3)

{
  undefined **ppuVar1;
  code *pcVar2;
  undefined **ppuVar3;
  
  if (param_2[1] == 2) {
    ppuVar1 = &g_mca_adsp_glink_qbg_ops_head;
    if (*param_2 != 0x8009) {
      ppuVar1 = &init_completion___key;
    }
    __mca_log_info("[mca_adsp_glink]%s:%d mca_adsp receive notification %d, owner %d\n",
                   "mca_adsp_glink_handle_notification",0x11f,param_2[3]);
    ppuVar3 = (undefined **)*ppuVar1;
    if (ppuVar3 != ppuVar1) {
      do {
        pcVar2 = *(code **)(ppuVar3[3] + 0x10);
        if (pcVar2 != (code *)0x0) {
          if (*(int *)(pcVar2 + -4) != 0x3f3e902d) {
                    /* WARNING: Does not return */
            pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x1012c4);
            (*pcVar2)();
          }
          (*pcVar2)(param_2[3],param_2 + 4,0x100,ppuVar3[2]);
        }
        ppuVar3 = (undefined **)*ppuVar3;
      } while (ppuVar3 != ppuVar1);
    }
  }
  else {
    if ((param_3 == 0x118) && (param_2[4] == 0)) {
      if (param_2[5] != *(int *)(param_1 + 0xd8)) {
        __mca_log_err("[mca_adsp_glink]%s:%d invalid seq_num: %d != %d\n",
                      "mca_adsp_glink_handle_message",0x136,*(int *)(param_1 + 0xd8),param_2[5],
                      0x118);
        return 0;
      }
      if (param_2[2] == 1) {
        memcpy((void *)(param_1 + 0xdc),param_2 + 6,0x100);
      }
    }
    else {
      __mca_log_err("[mca_adsp_glink]%s:%d glink retcode error, property_id: %d, retcode: %d, len: %lu %lu\n"
                    ,"mca_adsp_glink_handle_message",0x12f,param_2[3],param_2[4],param_3,0x118);
      *(int *)(param_1 + 0xd4) = param_2[4];
    }
    complete(param_1 + 0x48);
  }
  return 0;
}


/* ==== FUNC mca_adsp_glink_sync_work @ 0010137c size=184 ==== */

void mca_adsp_glink_sync_work(void)

{
  code *pcVar1;
  undefined **ppuVar2;
  
  ppuVar2 = (undefined **)init_completion___key;
  do {
    if (ppuVar2 == &init_completion___key) {
      ppuVar2 = (undefined **)g_mca_adsp_glink_qbg_ops_head;
      do {
        if (ppuVar2 == &g_mca_adsp_glink_qbg_ops_head) {
          return;
        }
        pcVar1 = *(code **)(ppuVar2[3] + 8);
        if (pcVar1 != (code *)0x0) {
          if (*(int *)(pcVar1 + -4) != -0x5b771404) {
                    /* WARNING: Does not return */
            pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10141c);
            (*pcVar1)();
          }
          (*pcVar1)(ppuVar2[2]);
        }
        ppuVar2 = (undefined **)*ppuVar2;
      } while( true );
    }
    pcVar1 = *(code **)(ppuVar2[3] + 8);
    if (pcVar1 != (code *)0x0) {
      if (*(int *)(pcVar1 + -4) != -0x5b771404) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x1013d0);
        (*pcVar1)();
      }
      (*pcVar1)(ppuVar2[2]);
    }
    ppuVar2 = (undefined **)*ppuVar2;
  } while( true );
}


/* ==== FUNC init_module @ 00101734 size=44 ==== */

void init_module(void)

{
  __platform_driver_register(&mca_adsp_driver,&__this_module);
  return;
}


/* ==== FUNC cleanup_module @ 00101764 size=36 ==== */

void cleanup_module(void)

{
  platform_driver_unregister(&mca_adsp_driver);
  return;
}


/* THUNK mutex_lock @ 00103000 -> <EXTERNAL>::mutex_lock */
/* THUNK mutex_unlock @ 00103008 -> <EXTERNAL>::mutex_unlock */
/* THUNK __mca_log_err @ 00103010 -> <EXTERNAL>::__mca_log_err */
/* THUNK pmic_glink_write @ 00103018 -> <EXTERNAL>::pmic_glink_write */
/* THUNK wait_for_completion_timeout @ 00103020 -> <EXTERNAL>::wait_for_completion_timeout */
/* THUNK kmalloc_trace @ 00103028 -> <EXTERNAL>::kmalloc_trace */
/* THUNK __list_add_valid_or_report @ 00103030 -> <EXTERNAL>::__list_add_valid_or_report */
/* THUNK queue_work_on @ 00103038 -> <EXTERNAL>::queue_work_on */
/* THUNK __platform_driver_register @ 00103040 -> <EXTERNAL>::__platform_driver_register */
/* THUNK __mutex_init @ 00103048 -> <EXTERNAL>::__mutex_init */
/* THUNK pmic_glink_register_client @ 00103050 -> <EXTERNAL>::pmic_glink_register_client */
/* THUNK devm_kmalloc @ 00103058 -> <EXTERNAL>::devm_kmalloc */
/* THUNK __init_swait_queue_head @ 00103060 -> <EXTERNAL>::__init_swait_queue_head */
/* THUNK __mca_log_info @ 00103068 -> <EXTERNAL>::__mca_log_info */
/* THUNK complete @ 00103070 -> <EXTERNAL>::complete */
/* THUNK platform_driver_unregister @ 00103078 -> <EXTERNAL>::platform_driver_unregister */
/* THUNK memcpy @ 00103090 -> <EXTERNAL>::memcpy */
/* THUNK __stack_chk_fail @ 00103098 -> <EXTERNAL>::__stack_chk_fail */
