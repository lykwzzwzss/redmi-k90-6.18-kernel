/* ==== FUNC optee_bm_enable @ 00104168 size=56 ==== */

void optee_bm_enable(void)

{
  on_each_cpu_cond_mask(0,optee_pmu_setup_llvm_16331814653463805737,0,1,&__cpu_online_mask);
  return;
}


/* ==== FUNC optee_pmu_setup.llvm.16331814653463805737 @ 001041a4 size=44 ==== */

void optee_pmu_setup_llvm_16331814653463805737(void)

{
  ulong uVar1;
  
  pmuserenr_el0 = 5;
  pmcr_el0 = 0xe;
  pmcntenset_el0 = 0xffffffff80000000;
  uVar1 = pmcr_el0;
  pmcr_el0 = uVar1 & 0x3e | 1;
  return;
}


/* ==== FUNC optee_bm_disable @ 001041d4 size=56 ==== */

void optee_bm_disable(void)

{
  on_each_cpu_cond_mask(0,optee_pmu_disable_llvm_16331814653463805737,0,1,&__cpu_online_mask);
  return;
}


/* ==== FUNC optee_pmu_disable.llvm.16331814653463805737 @ 00104210 size=28 ==== */

void optee_pmu_disable_llvm_16331814653463805737(void)

{
  ulong uVar1;
  
  pmuserenr_el0 = 0;
  uVar1 = pmcr_el0;
  pmcr_el0 = uVar1 & 1 | 0x3e;
  return;
}


/* ==== FUNC optee_bm_timestamp @ 00104230 size=284 ==== */

void optee_bm_timestamp(void)

{
  ulong *puVar1;
  int iVar2;
  long lVar3;
  char cVar4;
  bool bVar5;
  long lVar6;
  long lVar7;
  ulong *puVar8;
  ulong uVar9;
  ulong unaff_x30;
  
  down_read(&optee_bench_ts_rwsem);
  if (optee_bench_ts_global != (ulong *)0x0) {
    lVar6 = sp_el0;
    *(int *)(lVar6 + 0x10) = *(int *)(lVar6 + 0x10) + 1;
    puVar8 = optee_bench_ts_global;
    lVar3 = tpidr_el1;
    iVar2 = *(int *)(&cpu_number + lVar3);
    if ((ulong)(long)iVar2 < *optee_bench_ts_global) {
      puVar1 = optee_bench_ts_global + (long)iVar2 * 0x62 + 1;
      do {
        uVar9 = *puVar1;
        cVar4 = '\x01';
        bVar5 = (bool)ExclusiveMonitorPass(puVar1,0x10);
        if (bVar5) {
          *puVar1 = uVar9 + 1;
          cVar4 = ExclusiveMonitorsStatus();
        }
      } while (cVar4 != '\0');
      lVar7 = pmccntr_el0;
      uVar9 = uVar9 & 0x1f;
      lVar3 = (long)iVar2;
      puVar8[lVar3 * 0x62 + uVar9 * 3 + 3] = lVar7 << 6;
      puVar8[lVar3 * 0x62 + uVar9 * 3 + 4] = unaff_x30;
      puVar8[lVar3 * 0x62 + uVar9 * 3 + 5] = 0x20000000;
      up_read(&optee_bench_ts_rwsem);
      lVar3 = *(long *)(lVar6 + 0x10) + -1;
      *(int *)(lVar6 + 0x10) = (int)lVar3;
      if ((lVar3 == 0) || (*(long *)(lVar6 + 0x10) == 0)) {
        preempt_schedule();
        return;
      }
      return;
    }
    lVar3 = *(long *)(lVar6 + 0x10) + -1;
    *(int *)(lVar6 + 0x10) = (int)lVar3;
    if ((lVar3 == 0) || (*(long *)(lVar6 + 0x10) == 0)) {
      preempt_schedule();
    }
  }
  up_read(&optee_bench_ts_rwsem);
  return;
}


/* ==== FUNC optee_cq_wait_init @ 00104368 size=140 ==== */

void optee_cq_wait_init(long param_1,long *param_2)

{
  long *plVar1;
  long *plVar2;
  
  mutex_lock();
  *(undefined4 *)(param_2 + 2) = 0;
  __init_swait_queue_head(param_2 + 3,"&x->wait",&optee_svc_llvm_14233887936207460298);
  plVar1 = (long *)(param_1 + 0x30);
  plVar2 = *(long **)(param_1 + 0x38);
  if (((plVar1 == param_2) || (plVar2 == param_2)) || ((long *)*plVar2 != plVar1)) {
    __list_add_valid_or_report(param_2);
  }
  else {
    *(long **)(param_1 + 0x38) = param_2;
    *param_2 = (long)plVar1;
    param_2[1] = (long)plVar2;
    *plVar2 = (long)param_2;
  }
  mutex_unlock(param_1);
  return;
}


/* ==== FUNC optee_cq_wait_for_completion @ 001043f8 size=200 ==== */

void optee_cq_wait_for_completion(long param_1,long *param_2)

{
  long *plVar1;
  long *plVar2;
  long lVar3;
  
  wait_for_completion(param_2 + 2);
  mutex_lock(param_1);
  plVar2 = (long *)param_2[1];
  if (((long *)*plVar2 == param_2) && (lVar3 = *param_2, *(long **)(lVar3 + 8) == param_2)) {
    *(long **)(lVar3 + 8) = plVar2;
    *plVar2 = lVar3;
  }
  else {
    __list_del_entry_valid_or_report(param_2);
  }
  *(undefined4 *)(param_2 + 2) = 0;
  plVar2 = (long *)(param_1 + 0x30);
  *param_2 = -0x2152ffffffffff00;
  param_2[1] = -0x2152fffffffffede;
  plVar1 = *(long **)(param_1 + 0x38);
  if (((plVar2 == param_2) || (plVar1 == param_2)) || ((long *)*plVar1 != plVar2)) {
    __list_add_valid_or_report(param_2);
  }
  else {
    *(long **)(param_1 + 0x38) = param_2;
    *param_2 = (long)plVar2;
    param_2[1] = (long)plVar1;
    *plVar1 = (long)param_2;
  }
  mutex_unlock(param_1);
  return;
}


/* ==== FUNC optee_cq_wait_final @ 001044c4 size=236 ==== */

void optee_cq_wait_final(long param_1,long *param_2)

{
  ulong uVar1;
  long *plVar2;
  long lVar3;
  long *plVar4;
  
  mutex_lock();
  plVar2 = (long *)param_2[1];
  if (((long *)*plVar2 == param_2) && (lVar3 = *param_2, *(long **)(lVar3 + 8) == param_2)) {
    *(long **)(lVar3 + 8) = plVar2;
    *plVar2 = lVar3;
  }
  else {
    __list_del_entry_valid_or_report(param_2);
  }
  plVar2 = (long *)(param_1 + 0x30);
  *param_2 = -0x2152ffffffffff00;
  param_2[1] = -0x2152fffffffffede;
  plVar4 = plVar2;
  do {
    plVar4 = (long *)*plVar4;
    if (plVar4 == plVar2) goto LAB_00104550;
    uVar1 = completion_done(plVar4 + 2);
  } while ((uVar1 & 1) != 0);
  complete(plVar4 + 2);
LAB_00104550:
  uVar1 = completion_done(param_2 + 2);
  if ((uVar1 & 1) != 0) {
    plVar4 = plVar2;
    do {
      plVar4 = (long *)*plVar4;
      if (plVar4 == plVar2) goto LAB_00104584;
      uVar1 = completion_done(plVar4 + 2);
    } while ((uVar1 & 1) != 0);
    complete(plVar4 + 2);
  }
LAB_00104584:
  mutex_unlock(param_1);
  return;
}


/* ==== FUNC optee_open_session @ 001045b4 size=976 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int optee_open_session(long *param_1,undefined8 *param_2,undefined8 param_3)

{
  uint uVar1;
  undefined4 uVar2;
  undefined8 uVar3;
  long lVar4;
  undefined8 uVar5;
  undefined4 uVar6;
  long lVar7;
  int iVar8;
  int iVar9;
  char *__s;
  size_t sVar10;
  undefined4 *puVar11;
  long *plVar12;
  long *plVar13;
  long *plVar14;
  code *pcVar15;
  long lVar16;
  undefined8 local_278;
  undefined8 uStack_270;
  undefined1 auStack_268 [512];
  long local_68;
  
  lVar4 = sp_el0;
  local_68 = *(long *)(lVar4 + 0x620);
  lVar7 = sp_el0;
  lVar4 = param_1[1];
  iVar9 = *(int *)((long)param_2 + 0x34);
  local_278 = 0;
  uStack_270 = 0;
  lVar16 = *(long *)(*param_1 + 200);
  memset(auStack_268,0,0x200);
  __s = (char *)d_path(*(long *)(*(long *)(lVar7 + 0x5a8) + 0x418) + 0xa8,auStack_268,0x200);
  sVar10 = strlen(__s);
  if ((((int)sVar10 != 0xb) && (((int)sVar10 < 0xc || (__s[0xb] != '/')))) ||
     (iVar8 = strncmp(__s,"/vendor/bin",0xb), iVar8 != 0)) {
    sVar10 = strlen(__s);
    if ((((int)sVar10 != 8) && (((int)sVar10 < 9 || (__s[8] != '/')))) ||
       (iVar8 = strncmp(__s,"/odm/bin",8), iVar8 != 0)) {
      sVar10 = strlen(__s);
      if ((((int)sVar10 != 0x28) && (((int)sVar10 < 0x29 || (__s[0x28] != '/')))) ||
         (iVar8 = strncmp(__s,"/apex/com.google.android.widevine/bin/hw",0x28), iVar8 != 0)) {
        _printk(&DAT_00103831,"auth_ca_name",__s);
        _printk(&DAT_00101c13,"optee_open_session");
        iVar9 = -0x16;
        goto LAB_001047b0;
      }
    }
  }
  uVar1 = iVar9 + 2;
  puVar11 = (undefined4 *)__kmalloc((ulong)uVar1 * 0x20 + 0x20,0xdc0);
  if (puVar11 == (undefined4 *)0x0) {
    iVar9 = -0xc;
    goto LAB_001047b0;
  }
  iVar9 = *(int *)((long)param_2 + 0x34);
  uVar6 = *(undefined4 *)((long)param_2 + 0x24);
  *puVar11 = 0;
  puVar11[3] = uVar6;
  puVar11[7] = iVar9 + 2;
  if ((uVar1 == 0) || (*(undefined8 *)(puVar11 + 8) = 0x101, uVar1 == 1)) {
                    /* WARNING: Does not return */
    pcVar15 = (code *)SoftwareBreakpoint(1,0x104980);
    (*pcVar15)();
  }
  uVar3 = *param_2;
  uVar5 = param_2[1];
  uVar1 = *(uint *)(param_2 + 4);
  *(undefined8 *)(puVar11 + 0x10) = 0x101;
  *(undefined8 *)(puVar11 + 10) = uVar3;
  *(undefined8 *)(puVar11 + 0xc) = uVar5;
  *(ulong *)(puVar11 + 0x16) = (ulong)uVar1;
  iVar9 = tee_session_calc_client_uuid(&local_278,(ulong)uVar1,param_2 + 2);
  if (iVar9 == 0) {
    uVar6 = *(undefined4 *)((long)param_2 + 0x34);
    *(undefined8 *)(puVar11 + 0x12) = local_278;
    *(undefined8 *)(puVar11 + 0x14) = uStack_270;
    pcVar15 = *(code **)(*(long *)(lVar16 + 0x10) + 8);
    if (*(int *)(pcVar15 + -4) != 0x529d0b4a) {
                    /* WARNING: Does not return */
      pcVar15 = (code *)SoftwareBreakpoint(0x8228,0x104794);
      (*pcVar15)();
    }
    iVar9 = (*pcVar15)(lVar16,puVar11 + 0x18,uVar6,param_3);
    if (iVar9 == 0) {
      plVar12 = (long *)kmalloc_trace(___mutex_init,0xdc0,0x18);
      if (plVar12 == (long *)0x0) {
        iVar9 = -0xc;
      }
      else {
        if (*(int *)((code *)**(undefined8 **)(lVar16 + 0x10) + -4) != -0x15cd4e2) {
                    /* WARNING: Does not return */
          pcVar15 = (code *)SoftwareBreakpoint(0x8228,0x104830);
          (*pcVar15)();
        }
        iVar9 = (*(code *)**(undefined8 **)(lVar16 + 0x10))(param_1,puVar11);
        if (iVar9 == 0) {
          iVar9 = puVar11[5];
          if (iVar9 != 0) goto LAB_0010494c;
          *(undefined4 *)(plVar12 + 2) = puVar11[2];
          mutex_lock(lVar4);
          plVar13 = (long *)(lVar4 + 0x30);
          plVar14 = (long *)*plVar13;
          if ((((long *)plVar14[1] == plVar13) && (plVar12 != plVar13)) && (plVar14 != plVar12)) {
            plVar14[1] = (long)plVar12;
            *plVar12 = (long)plVar14;
            plVar12[1] = (long)plVar13;
            *plVar13 = (long)plVar12;
          }
          else {
            __list_add_valid_or_report(plVar12);
          }
          mutex_unlock(lVar4);
        }
        else {
          iVar9 = -0xfff2;
          *(undefined8 *)(puVar11 + 5) = 0x2ffff000e;
LAB_0010494c:
          _printk(&DAT_00101f78,"optee_open_session","optee_open_session",iVar9);
          kfree(plVar12);
        }
        pcVar15 = *(code **)(*(long *)(lVar16 + 0x10) + 0x10);
        if (*(int *)(pcVar15 + -4) != -0x25bf7522) {
                    /* WARNING: Does not return */
          pcVar15 = (code *)SoftwareBreakpoint(0x8228,0x1048b8);
          (*pcVar15)();
        }
        iVar9 = (*pcVar15)(lVar16,param_3,*(undefined4 *)((long)param_2 + 0x34),puVar11 + 0x18);
        if (iVar9 == 0) {
          uVar6 = puVar11[5];
          uVar2 = puVar11[6];
          iVar9 = 0;
          *(undefined4 *)(param_2 + 5) = puVar11[2];
          *(undefined4 *)((long)param_2 + 0x2c) = uVar6;
          *(undefined4 *)(param_2 + 6) = uVar2;
        }
        else {
          uVar6 = puVar11[2];
          *(undefined8 *)((long)param_2 + 0x2c) = 0x2ffff000e;
          optee_close_session(param_1,uVar6);
          iVar9 = 0;
        }
      }
    }
  }
  kfree(puVar11);
LAB_001047b0:
  lVar4 = sp_el0;
  if (*(long *)(lVar4 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar9;
}


/* ==== FUNC optee_close_session @ 00104988 size=316 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 optee_close_session(long *param_1,int param_2)

{
  undefined4 *puVar1;
  undefined8 uVar2;
  long *plVar3;
  code *pcVar4;
  long lVar5;
  long lVar6;
  long *plVar7;
  
  lVar6 = param_1[1];
  mutex_lock(lVar6);
  plVar7 = (long *)(lVar6 + 0x30);
  do {
    plVar7 = (long *)*plVar7;
    if (plVar7 == (long *)(lVar6 + 0x30)) goto LAB_00104a90;
  } while ((int)plVar7[2] != param_2);
  if (plVar7 == (long *)0x0) {
LAB_00104a90:
    mutex_unlock(lVar6);
    uVar2 = 0xffffffea;
  }
  else {
    plVar3 = (long *)plVar7[1];
    if (((long *)*plVar3 == plVar7) && (lVar5 = *plVar7, *(long **)(lVar5 + 8) == plVar7)) {
      *(long **)(lVar5 + 8) = plVar3;
      *plVar3 = lVar5;
    }
    else {
      __list_del_entry_valid_or_report(plVar7);
    }
    *plVar7 = -0x2152ffffffffff00;
    plVar7[1] = -0x2152fffffffffede;
    mutex_unlock(lVar6);
    kfree(plVar7);
    lVar6 = *(long *)(*param_1 + 200);
    puVar1 = (undefined4 *)kmalloc_trace(___mutex_init,0xdc0,0x20);
    if (puVar1 == (undefined4 *)0x0) {
      uVar2 = 0xfffffff4;
    }
    else {
      puVar1[7] = 0;
      *puVar1 = 2;
      puVar1[2] = param_2;
      pcVar4 = (code *)**(undefined8 **)(lVar6 + 0x10);
      if (*(int *)(pcVar4 + -4) != -0x15cd4e2) {
                    /* WARNING: Does not return */
        pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x104a7c);
        (*pcVar4)();
      }
      (*pcVar4)(param_1,puVar1);
      kfree(puVar1);
      uVar2 = 0;
    }
  }
  return uVar2;
}


/* ==== FUNC optee_close_session_helper @ 00104ac8 size=164 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 optee_close_session_helper(long *param_1,undefined4 param_2)

{
  undefined4 *puVar1;
  undefined8 uVar2;
  code *pcVar3;
  long lVar4;
  
  lVar4 = *(long *)(*param_1 + 200);
  puVar1 = (undefined4 *)kmalloc_trace(___mutex_init,0xdc0,0x20);
  if (puVar1 == (undefined4 *)0x0) {
    uVar2 = 0xfffffff4;
  }
  else {
    puVar1[7] = 0;
    *puVar1 = 2;
    puVar1[2] = param_2;
    pcVar3 = (code *)**(undefined8 **)(lVar4 + 0x10);
    if (*(int *)(pcVar3 + -4) != -0x15cd4e2) {
                    /* WARNING: Does not return */
      pcVar3 = (code *)SoftwareBreakpoint(0x8228,0x104b40);
      (*pcVar3)();
    }
    (*pcVar3)(param_1,puVar1);
    kfree(puVar1);
    uVar2 = 0;
  }
  return uVar2;
}


/* ==== FUNC optee_invoke_func @ 00104b70 size=444 ==== */

int optee_invoke_func(long *param_1,undefined8 *param_2,undefined8 param_3)

{
  long lVar1;
  uint uVar2;
  int iVar3;
  int iVar4;
  undefined4 *puVar5;
  undefined4 uVar6;
  code *pcVar7;
  undefined4 uVar8;
  undefined8 uVar9;
  long lVar10;
  long *plVar11;
  
  lVar1 = param_1[1];
  uVar2 = *(uint *)((long)param_2 + 0x14);
  lVar10 = *(long *)(*param_1 + 200);
  mutex_lock(lVar1);
  plVar11 = (long *)(lVar1 + 0x30);
  do {
    plVar11 = (long *)*plVar11;
    if (plVar11 == (long *)(lVar1 + 0x30)) {
      mutex_unlock(lVar1);
      goto LAB_00104cec;
    }
  } while (*(int *)(plVar11 + 2) != *(int *)((long)param_2 + 4));
  mutex_unlock(lVar1);
  if (plVar11 == (long *)0x0) {
LAB_00104cec:
    iVar3 = -0x16;
  }
  else {
    puVar5 = (undefined4 *)__kmalloc((ulong)uVar2 * 0x20 + 0x20,0xdc0);
    if (puVar5 == (undefined4 *)0x0) {
      iVar3 = -0xc;
    }
    else {
      uVar6 = *(undefined4 *)((long)param_2 + 0x14);
      uVar9 = *param_2;
      *puVar5 = 1;
      uVar8 = *(undefined4 *)(param_2 + 1);
      puVar5[7] = uVar6;
      *(undefined8 *)(puVar5 + 1) = uVar9;
      puVar5[3] = uVar8;
      pcVar7 = *(code **)(*(long *)(lVar10 + 0x10) + 8);
      if (*(int *)(pcVar7 + -4) != 0x529d0b4a) {
                    /* WARNING: Does not return */
        pcVar7 = (code *)SoftwareBreakpoint(0x8228,0x104c44);
        (*pcVar7)();
      }
      iVar3 = (*pcVar7)(lVar10,puVar5 + 8,uVar6,param_3);
      if (iVar3 == 0) {
        if (*(int *)((code *)**(undefined8 **)(lVar10 + 0x10) + -4) != -0x15cd4e2) {
                    /* WARNING: Does not return */
          pcVar7 = (code *)SoftwareBreakpoint(0x8228,0x104c78);
          (*pcVar7)();
        }
        iVar4 = (*(code *)**(undefined8 **)(lVar10 + 0x10))(param_1,puVar5);
        if (iVar4 != 0) {
          *(undefined8 *)(puVar5 + 5) = 0x2ffff000e;
        }
        pcVar7 = *(code **)(*(long *)(lVar10 + 0x10) + 0x10);
        if (*(int *)(pcVar7 + -4) != -0x25bf7522) {
                    /* WARNING: Does not return */
          pcVar7 = (code *)SoftwareBreakpoint(0x8228,0x104cc0);
          (*pcVar7)();
        }
        iVar4 = (*pcVar7)(lVar10,param_3,*(undefined4 *)((long)param_2 + 0x14),puVar5 + 8);
        if (iVar4 == 0) {
          uVar6 = puVar5[5];
          uVar8 = puVar5[6];
        }
        else {
          uVar8 = 2;
          *(undefined8 *)(puVar5 + 5) = 0x2ffff000e;
          uVar6 = 0xffff000e;
        }
        *(undefined4 *)((long)param_2 + 0xc) = uVar6;
        *(undefined4 *)(param_2 + 2) = uVar8;
      }
      kfree(puVar5);
    }
  }
  return iVar3;
}


/* ==== FUNC optee_cancel_req @ 00104d30 size=52 ==== */

undefined8 optee_cancel_req(void)

{
  _printk(&DAT_00102ca3,"optee_cancel_req","optee_cancel_req");
  return 0xfffffff3;
}


/* ==== FUNC optee_check_mem_type @ 00104d68 size=272 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 optee_check_mem_type(ulong param_1,long param_2)

{
  long lVar1;
  int iVar2;
  long lVar3;
  undefined8 uVar4;
  long local_78;
  ulong uStack_70;
  undefined8 local_68;
  undefined8 uStack_60;
  undefined8 local_58;
  undefined8 uStack_50;
  undefined7 local_48;
  undefined4 uStack_41;
  undefined5 uStack_3d;
  long local_38;
  
  lVar3 = sp_el0;
  local_38 = *(long *)(lVar3 + 0x620);
  lVar3 = sp_el0;
  lVar3 = *(long *)(lVar3 + 0x5a0);
  if (((param_1 & 0xffffc000000000) == 0xffff8000000000) &&
     (iVar2 = pfn_is_map_memory(_memstart_addr + ((long)(param_1 << 8) >> 8) + 0x8000000000U >> 0xc)
     , iVar2 != 0)) {
    uVar4 = 0;
  }
  else {
    lVar1 = lVar3 + 0x90;
    down_read(lVar1);
    local_78 = lVar3 + 0x40;
    local_58 = 0;
    uStack_50 = 0;
    local_68 = 0;
    uStack_60 = 1;
    local_48 = 0;
    uStack_3d = 0;
    uStack_41 = 0;
    uStack_70 = param_1;
    do {
      lVar3 = mas_find(&local_78,param_1 + param_2 * 0x1000 + -1);
      if (lVar3 == 0) {
        uVar4 = 0;
        goto code_r0x00104e3c;
      }
    } while ((*(byte *)(lVar3 + 0x18) & 0x1c) == 0);
    uVar4 = 0xffffffea;
code_r0x00104e3c:
    up_read(lVar1);
  }
  lVar3 = sp_el0;
  if (*(long *)(lVar3 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar4;
}


/* ==== FUNC get_optee_drv_state @ 00104eb0 size=12 ==== */

undefined8 get_optee_drv_state(void)

{
  return optee_svc_llvm_14233887936207460298;
}


/* ==== FUNC optee_open_common @ 00104ec0 size=224 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 optee_open_common(long *param_1,byte param_2)

{
  long *plVar1;
  long lVar2;
  undefined8 uVar3;
  long lVar4;
  long *plVar5;
  
  lVar4 = *param_1;
  plVar5 = *(long **)(lVar4 + 200);
  lVar2 = kmalloc_trace(_destroy_workqueue,0xdc0,0x40);
  if (lVar2 == 0) {
    uVar3 = 0xfffffff4;
  }
  else {
    if (lVar4 == *plVar5) {
      plVar1 = plVar5 + 0x1d;
      mutex_lock(plVar1);
      if (plVar5[0x23] != 0) {
        mutex_unlock(plVar1);
        kfree(lVar2);
        return 0xfffffff0;
      }
      plVar5[0x23] = (long)param_1;
      mutex_unlock(plVar1);
    }
    __mutex_init(lVar2,"&ctxdata->mutex",&tee_mutex);
    uVar3 = 0;
    *(long *)(lVar2 + 0x30) = lVar2 + 0x30;
    *(long *)(lVar2 + 0x38) = lVar2 + 0x30;
    *(byte *)((long)param_1 + 0x16) = param_2 & 1;
    param_1[1] = lVar2;
  }
  return uVar3;
}


/* ==== FUNC optee_release @ 00104fa4 size=188 ==== */

void optee_release(long param_1)

{
  undefined8 *puVar1;
  undefined8 *puVar2;
  undefined8 *puVar3;
  long lVar4;
  
  lVar4 = *(long *)(param_1 + 8);
  if (lVar4 != 0) {
    puVar3 = *(undefined8 **)(lVar4 + 0x30);
    while (puVar3 != (undefined8 *)(lVar4 + 0x30)) {
      puVar1 = (undefined8 *)*puVar3;
      puVar2 = (undefined8 *)puVar3[1];
      if (((undefined8 *)*puVar2 == puVar3) && ((undefined8 *)puVar1[1] == puVar3)) {
        puVar1[1] = puVar2;
        *puVar2 = puVar1;
      }
      else {
        __list_del_entry_valid_or_report(puVar3);
      }
      *puVar3 = 0xdead000000000100;
      puVar3[1] = 0xdead000000000122;
      optee_close_session_helper(param_1,*(undefined4 *)(puVar3 + 2));
      kfree(puVar3);
      puVar3 = puVar1;
    }
    kfree(lVar4);
    *(undefined8 *)(param_1 + 8) = 0;
  }
  return;
}


/* ==== FUNC optee_release_supp @ 00105064 size=224 ==== */

void optee_release_supp(long *param_1)

{
  undefined8 *puVar1;
  long lVar2;
  undefined8 *puVar3;
  undefined8 *puVar4;
  long lVar5;
  
  lVar2 = param_1[1];
  lVar5 = *(long *)(*param_1 + 200);
  if (lVar2 != 0) {
    puVar4 = *(undefined8 **)(lVar2 + 0x30);
    while (puVar4 != (undefined8 *)(lVar2 + 0x30)) {
      puVar1 = (undefined8 *)*puVar4;
      puVar3 = (undefined8 *)puVar4[1];
      if (((undefined8 *)*puVar3 == puVar4) && ((undefined8 *)puVar1[1] == puVar4)) {
        puVar1[1] = puVar3;
        *puVar3 = puVar1;
      }
      else {
        __list_del_entry_valid_or_report(puVar4);
      }
      *puVar4 = 0xdead000000000100;
      puVar4[1] = 0xdead000000000122;
      optee_close_session_helper(param_1,*(undefined4 *)(puVar4 + 2));
      kfree(puVar4);
      puVar4 = puVar1;
    }
    kfree(lVar2);
    param_1[1] = 0;
  }
  if (*(long *)(lVar5 + 0x180) != 0) {
    destroy_workqueue();
    *(undefined8 *)(lVar5 + 0x180) = 0;
  }
  optee_supp_release(lVar5 + 0xe8);
  return;
}


/* ==== FUNC to_msg_param_tmp_mem @ 00105148 size=156 ==== */

void to_msg_param_tmp_mem(long *param_1,long *param_2)

{
  undefined8 uVar1;
  long lVar2;
  long local_30;
  long local_28;
  
  lVar2 = sp_el0;
  local_28 = *(long *)(lVar2 + 0x620);
  *param_1 = *param_2 + 4;
  param_1[3] = param_2[3];
  param_1[2] = param_2[2];
  if (param_2[3] == 0) {
    lVar2 = 0;
  }
  else {
    local_30 = 0;
    uVar1 = tee_shm_get_pa(param_2[3],param_2[1],&local_30);
    if ((int)uVar1 != 0) goto LAB_001051b8;
    lVar2 = local_30;
  }
  uVar1 = 0;
  param_1[1] = lVar2;
LAB_001051b8:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar1);
  }
  return;
}


/* ==== FUNC from_msg_param_tmp_mem @ 001051e8 size=212 ==== */

void from_msg_param_tmp_mem(ulong *param_1,int param_2,long param_3)

{
  undefined8 uVar1;
  long lVar2;
  ulong uVar3;
  ulong uVar4;
  long local_40;
  long local_38;
  
  lVar2 = sp_el0;
  local_38 = *(long *)(lVar2 + 0x620);
  *param_1 = (ulong)(param_2 - 4);
  param_1[2] = *(ulong *)(param_3 + 0x10);
  uVar4 = *(ulong *)(param_3 + 0x18);
  if (uVar4 == 0) {
    uVar1 = 0;
    param_1[1] = 0;
    param_1[3] = 0;
  }
  else {
    local_40 = 0;
    uVar1 = tee_shm_get_pa(uVar4,0,&local_40);
    if ((int)uVar1 == 0) {
      lVar2 = *(long *)(param_3 + 8);
      param_1[3] = uVar4;
      uVar3 = lVar2 - local_40;
      param_1[1] = uVar3;
      if ((param_1[2] == 0) ||
         (uVar1 = tee_shm_get_pa(uVar4,uVar3 + param_1[2] + -1,0), (int)uVar1 == 0)) {
        uVar1 = 0;
      }
    }
  }
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar1);
  }
  return;
}


/* ==== FUNC optee_remove_common @ 001052c0 size=68 ==== */

void optee_remove_common(undefined8 *param_1)

{
  tee_device_unregister(*param_1);
  tee_device_unregister(param_1[1]);
  tee_shm_pool_free(param_1[0x2e]);
  idr_destroy(param_1 + 0x27);
  return;
}


/* ==== FUNC init_module @ 00105308 size=1976 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

ulong init_module(void)

{
  ulong *puVar1;
  char cVar2;
  bool bVar3;
  code *pcVar4;
  int iVar5;
  uint uVar6;
  ulong *puVar7;
  long lVar8;
  undefined *puVar9;
  long *plVar10;
  uint *puVar11;
  long *plVar12;
  long *plVar13;
  ulong uVar14;
  ulong uVar15;
  ulong uVar16;
  char local_88 [24];
  long local_70;
  long local_68;
  long local_60;
  undefined8 local_58;
  undefined8 uStack_50;
  long local_48;
  
  lVar8 = sp_el0;
  local_48 = *(long *)(lVar8 + 0x620);
  local_88[0x10] = '\0';
  local_88[0x11] = '\0';
  local_88[0x12] = '\0';
  local_88[0x13] = '\0';
  local_88[0] = '\0';
  local_88[1] = '\0';
  local_88[2] = '\0';
  local_88[3] = '\0';
  local_88[4] = '\0';
  local_88[5] = '\0';
  local_88[6] = '\0';
  local_88[7] = '\0';
  local_88[8] = '\0';
  local_88[9] = '\0';
  local_88[10] = '\0';
  local_88[0xb] = '\0';
  local_88[0xc] = '\0';
  local_88[0xd] = '\0';
  local_88[0xe] = '\0';
  local_88[0xf] = '\0';
  _printk(&DAT_0010158a,"mitee_core_init");
  iVar5 = mitee_tee_init();
  if (iVar5 != 0) {
    plVar13 = (long *)0xffffffea;
    goto LAB_0010537c;
  }
  puVar7 = (ulong *)kmalloc_trace(_snprintf,0xdc0,0x308);
  if (puVar7 == (ulong *)0x0) {
    plVar13 = (long *)0xfffffff4;
  }
  else {
    lVar8 = of_find_compatible_node(0,0,"xiaomi,mitee");
    if (lVar8 == 0) {
      plVar13 = (long *)0xffffffed;
      puVar9 = &DAT_00101d7b;
LAB_00105648:
      _printk(puVar9,"mitee_parse_dts","xiaomi,mitee");
      puVar9 = &DAT_001021a0;
LAB_00105664:
      _printk(puVar9,"mitee_core_init");
    }
    else {
      puVar7[0x3a] = 0;
      uVar6 = of_property_count_elems_of_size(lVar8,"binding-core",4);
      uVar14 = (ulong)uVar6;
      if (0 < (int)uVar6) {
        puVar11 = (uint *)__kmalloc(uVar14 << 2,0xdc0);
        if (puVar11 == (uint *)0x0) {
          _printk(&DAT_00101e9f,"mitee_get_cpu_allows",uVar14);
          plVar13 = (long *)0xfffffff4;
        }
        else {
          uVar6 = of_property_read_variable_u32_array(lVar8,"binding-core",puVar11,uVar14,0);
          if (-1 < (int)uVar6) {
            do {
              if (uVar14 == 0) {
                    /* WARNING: Does not return */
                pcVar4 = (code *)SoftwareBreakpoint(1,0x105acc);
                (*pcVar4)();
              }
              uVar6 = *puVar11;
              if (uVar6 < _nr_cpu_ids) {
                puVar1 = puVar7 + (ulong)(uVar6 >> 6) + 0x3a;
                Hint_Prefetch(puVar1,2,0,1);
                do {
                  cVar2 = '\x01';
                  bVar3 = (bool)ExclusiveMonitorPass(puVar1,0x10);
                  if (bVar3) {
                    *puVar1 = *puVar1 | 1L << ((ulong)uVar6 & 0x3f);
                    cVar2 = ExclusiveMonitorsStatus();
                  }
                } while (cVar2 != '\0');
              }
              uVar14 = uVar14 - 1;
              puVar11 = puVar11 + 1;
            } while (uVar14 != 0);
            _printk(&DAT_001036f0,"mitee_get_cpu_allows",_nr_cpu_ids,puVar7 + 0x3a);
            goto LAB_00105424;
          }
          plVar13 = (long *)(ulong)uVar6;
          _printk(&DAT_00101724,"mitee_get_cpu_allows",plVar13,"binding-core");
        }
        puVar9 = &DAT_001014c8;
        goto LAB_00105648;
      }
      _printk(&DAT_00101fe8,"mitee_get_cpu_allows",uVar14);
      puVar7[0x3a] = ___cpu_online_mask;
LAB_00105424:
      puVar7[3] = (ulong)&mitee_msgq_com_ops;
      lVar8 = of_find_property(lVar8,"tui-supported",0);
      *(bool *)(puVar7 + 0x60) = lVar8 != 0;
      if (*(int *)(*(code **)(puVar7[3] + 8) + -4) != 0x36b1c5a6) {
                    /* WARNING: Does not return */
        pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x105470);
        (*pcVar4)();
      }
      uVar6 = (**(code **)(puVar7[3] + 8))();
      if (uVar6 != 0) {
        plVar13 = (long *)(ulong)uVar6;
        puVar9 = &DAT_00101fa8;
        goto LAB_00105664;
      }
      ctx_0_llvm_6596088374092623831 = puVar7[3];
      local_58 = 0;
      uStack_50 = 0;
      puVar7[0x2e] = 0xffffffffffffffea;
      local_68 = 0;
      local_60 = 0;
      local_70 = 10;
      if (*(int *)(*(code **)(ctx_0_llvm_6596088374092623831 + 0x20) + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
        pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x1054bc);
        (*pcVar4)();
      }
      iVar5 = (**(code **)(ctx_0_llvm_6596088374092623831 + 0x20))(&local_70);
      if (iVar5 == 0) {
        if (local_60 == 1) {
          _printk(&DAT_00102cd0,"optee_shm_memremap",local_70,local_68);
          uVar15 = local_70 + 0xfffU & 0xfffffffffffff000;
          uVar16 = (local_68 + local_70 & 0xfffffffffffff000U) - uVar15;
          if (uVar16 < 0x2000) {
            puVar9 = &DAT_00101323;
            goto LAB_001056b4;
          }
          uVar14 = memremap(uVar15,uVar16,1);
          if (uVar14 == 0) {
            puVar9 = &DAT_00103221;
            goto LAB_001056b4;
          }
          plVar10 = (long *)tee_shm_pool_mgr_alloc_res_mem(uVar14,uVar15,0x1000,3);
          if (plVar10 < (long *)0xfffffffffffff001) {
            plVar12 = (long *)tee_shm_pool_mgr_alloc_res_mem
                                        (uVar14 + 0x1000,uVar15 + 0x1000,uVar16 - 0x1000,0xc);
            if ((long *)0xfffffffffffff000 < plVar12) {
              plVar13 = plVar12;
LAB_001057fc:
              if (*(int *)(*(code **)(*plVar10 + 0x10) + -4) != -0x364d7c43) {
                    /* WARNING: Does not return */
                pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x105820);
                (*pcVar4)();
              }
              (**(code **)(*plVar10 + 0x10))(plVar10);
              goto LAB_00105824;
            }
            plVar13 = (long *)tee_shm_pool_alloc(plVar10,plVar12);
            if ((long *)0xfffffffffffff000 < plVar13) {
              if (*(int *)(*(code **)(*plVar12 + 0x10) + -4) != -0x364d7c43) {
                    /* WARNING: Does not return */
                pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x1057f8);
                (*pcVar4)();
              }
              (**(code **)(*plVar12 + 0x10))(plVar12);
              goto LAB_001057fc;
            }
          }
          else {
            plVar13 = plVar10;
LAB_00105824:
            memunmap(uVar14);
            uVar14 = 0;
          }
          puVar7[0x2e] = (ulong)plVar13;
          if (plVar13 < (long *)0xfffffffffffff001) goto LAB_001055e0;
        }
        else {
          puVar9 = &DAT_00102eb8;
LAB_001056b4:
          _printk(puVar9,"optee_shm_memremap");
          plVar13 = (long *)0xffffffffffffffea;
        }
        puVar7[0x2e] = 0;
      }
      else {
        _printk(&DAT_001033ea,"optee_shm_memremap",iVar5);
        plVar13 = (long *)0x0;
        uVar14 = 0;
        puVar7[0x2e] = 0;
LAB_001055e0:
        puVar7[2] = (ulong)&optee_param_ops;
        *(undefined4 *)(puVar7 + 0x2f) = 4;
        uVar15 = tee_device_alloc(&optee_clnt_desc,0,plVar13,puVar7);
        if (uVar15 < 0xfffffffffffff001) {
          puVar7[1] = uVar15;
          uVar15 = tee_device_alloc(&optee_supp_desc,0,puVar7[0x2e],puVar7);
          if (uVar15 < 0xfffffffffffff001) {
            *puVar7 = uVar15;
            uVar16 = tee_device_register(puVar7[1]);
            plVar13 = (long *)(uVar16 & 0xffffffff);
            if ((int)uVar16 == 0) {
              uVar16 = tee_device_register(*puVar7);
              plVar13 = (long *)(uVar16 & 0xffffffff);
              if ((int)uVar16 == 0) {
                __mutex_init(puVar7 + 5,"&optee->call_queue.mutex",&read_b_buf);
                puVar7[0xb] = (ulong)(puVar7 + 0xb);
                puVar7[0xc] = (ulong)(puVar7 + 0xb);
                optee_wait_queue_init(puVar7 + 0xd);
                mitee_rpc_callback_queue_init(puVar7 + 0x15);
                optee_supp_init(puVar7 + 0x1d);
                puVar7[4] = uVar14;
                optee_svc_llvm_14233887936207460298 = puVar7;
                *(undefined4 *)(puVar7 + 0x37) = 0;
                puVar7[0x38] = 0;
                uVar16 = platform_device_alloc("mitee_memlog",0);
                puVar7[0x39] = uVar16;
                if ((uVar16 != 0) && (uVar16 < 0xfffffffffffff001)) {
                  platform_device_add();
                  uVar6 = mitee_memlog_probe(puVar7[0x39]);
                  if (uVar6 == 0) {
                    puVar7[0x58] = 0x100000000;
                    puVar7[0x59] = (ulong)(puVar7 + 0x59);
                    puVar7[0x5a] = (ulong)(puVar7 + 0x59);
                    uVar15 = mitee_msg_queue_init(puVar7 + 0x3b);
                    if ((int)uVar15 == 0) {
                      uVar6 = mitee_msg_queue_register();
                      if (uVar6 == 0) {
                        mitee_task_list_init(puVar7 + 0x4d);
                        __init_waitqueue_head(puVar7 + 0x5c,"&optee->workers_wq",&read_b_buf);
                        snprintf(local_88,0xf,"mitee_worker/%d",0);
                        uVar15 = kthread_create_on_node
                                           (mitee_worker,puVar7,0xffffffff,&DAT_00102200,local_88);
                        puVar7[0x5f] = uVar15;
                        if (uVar15 < 0xfffffffffffff001) {
                          set_user_nice(uVar15,0xffffffffffffffec);
                          wake_up_process(puVar7[0x5f]);
                          on_each_cpu_cond_mask
                                    (0,optee_pmu_setup_llvm_16331814653463805737,0,1,
                                     &__cpu_online_mask);
                          if ((char)puVar7[0x60] == '\0') {
                            _printk(&DAT_001031e2,"mitee_core_init");
                          }
                          else {
                            iVar5 = mitee_tui_init();
                            if (iVar5 != 0) {
                              _printk(&DAT_001029c6,"mitee_core_init",iVar5);
                            }
                          }
                          _printk(&DAT_001029fa,"mitee_core_init");
                          plVar13 = (long *)0x0;
                          goto LAB_0010537c;
                        }
                        _printk(&DAT_0010298e,"mitee_core_init","mitee_core_init");
                        idr_destroy(puVar7 + 0x53);
                      }
                      else {
                        uVar15 = (ulong)uVar6;
                        _printk(&DAT_001021c5,"mitee_core_init",uVar15);
                      }
                      mitee_msg_queue_deinit(puVar7 + 0x3b);
                    }
                    else {
                      uVar15 = uVar15 & 0xffffffff;
                      _printk(&DAT_00102fee,"mitee_core_init",uVar15);
                    }
                    mitee_memlog_remove(puVar7[0x39]);
                  }
                  else {
                    uVar15 = (ulong)uVar6;
                    _printk(&DAT_00103476,"mitee_core_init",uVar15);
                  }
                  platform_device_del(puVar7[0x39]);
                }
                idr_destroy(puVar7 + 0x27);
                plVar13 = (long *)(uVar15 & 0xffffffff);
              }
            }
            tee_device_unregister(*puVar7);
          }
          else {
            plVar13 = (long *)(uVar15 & 0xffffffff);
          }
          tee_device_unregister(puVar7[1]);
        }
        else {
          plVar13 = (long *)(uVar15 & 0xffffffff);
        }
        if (puVar7[0x2e] != 0) {
          tee_shm_pool_free();
        }
        if (uVar14 != 0) {
          memunmap(uVar14);
        }
      }
      if (*(int *)(*(code **)(puVar7[3] + 0x10) + -4) != -0x5abf98f4) {
                    /* WARNING: Does not return */
        pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x105860);
        (*pcVar4)();
      }
      (**(code **)(puVar7[3] + 0x10))();
    }
    kfree(puVar7);
  }
  mitee_tee_exit();
LAB_0010537c:
  lVar8 = sp_el0;
  if (*(long *)(lVar8 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return (ulong)plVar13 & 0xffffffff;
}


/* ==== FUNC cleanup_module @ 00105ad0 size=240 ==== */

void cleanup_module(void)

{
  undefined8 *puVar1;
  code *pcVar2;
  int iVar3;
  
  puVar1 = optee_svc_llvm_14233887936207460298;
  if (*(char *)(optee_svc_llvm_14233887936207460298 + 0x60) == '\0') {
    _printk(&DAT_00101915,"optee_core_exit");
  }
  else {
    iVar3 = mitee_tui_exit();
    if (iVar3 != 0) {
      _printk(&DAT_001018e5,"optee_core_exit",iVar3);
    }
  }
  tee_device_unregister(*puVar1);
  tee_device_unregister(puVar1[1]);
  tee_shm_pool_free(puVar1[0x2e]);
  idr_destroy(puVar1 + 0x27);
  if (*(int *)(*(code **)(puVar1[3] + 0x10) + -4) != -0x5abf98f4) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x105b38);
    (*pcVar2)();
  }
  (**(code **)(puVar1[3] + 0x10))();
  mitee_msg_queue_deinit(puVar1 + 0x3b);
  idr_destroy(puVar1 + 0x53);
  kthread_stop(puVar1[0x5f]);
  kfree(puVar1);
  on_each_cpu_cond_mask(0,optee_pmu_disable_llvm_16331814653463805737,0,1,&__cpu_online_mask);
  return;
}


/* ==== FUNC optee_do_call_with_arg @ 00105bc4 size=268 ==== */

undefined8 optee_do_call_with_arg(long *param_1,undefined8 param_2)

{
  long lVar1;
  int iVar2;
  ulong uVar3;
  code *pcVar4;
  undefined8 uVar5;
  long lVar6;
  
  lVar6 = *(long *)(*param_1 + 200);
  pcVar4 = *(code **)(*(long *)(lVar6 + 0x18) + 0x18);
  if (*(int *)(pcVar4 + -4) != 0x7f76d6d2) {
                    /* WARNING: Does not return */
    pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x105c08);
    (*pcVar4)();
  }
  iVar2 = (*pcVar4)();
  if (iVar2 == 3) {
    lVar1 = lVar6 + 0x2c0;
    down(lVar1);
    uVar3 = mitee_task_alloc(param_1,1,param_2);
    if (uVar3 < 0xfffffffffffff001) {
      __wake_up(lVar6 + 0x2e0,3,1,0);
      wait_for_completion(uVar3 + 0x18);
      mitee_task_free(param_1,*(undefined4 *)(uVar3 + 0x40));
      uVar5 = 0;
    }
    else {
      _printk(&DAT_00102b01,"optee_do_call_with_arg","optee_do_call_with_arg");
      up(lVar1);
      uVar5 = 0xfffffff4;
    }
    up(lVar1);
  }
  else {
    _printk(&DAT_00102521,"optee_do_call_with_arg","optee_do_call_with_arg");
    uVar5 = 0xfffffff5;
  }
  return uVar5;
}


/* ==== FUNC optee_to_msg_param @ 00105cd4 size=432 ==== */

int optee_to_msg_param(long param_1,long *param_2,long param_3,long *param_4)

{
  int iVar1;
  long lVar2;
  code *pcVar3;
  long local_50;
  long local_48;
  
  lVar2 = sp_el0;
  local_48 = *(long *)(lVar2 + 0x620);
  if (param_3 != 0) {
    do {
      lVar2 = *param_4;
      if (lVar2 - 1U < 3) {
        *param_2 = lVar2;
        param_2[1] = param_4[1];
        param_2[2] = param_4[2];
        param_2[3] = param_4[3];
      }
      else if (lVar2 - 5U < 3) {
        if ((param_4[3] == 0) || ((*(byte *)(param_4[3] + 0x3c) >> 3 & 1) == 0)) {
          *param_2 = lVar2 + 4;
          param_2[3] = param_4[3];
          param_2[2] = param_4[2];
          if (param_4[3] == 0) {
            lVar2 = 0;
          }
          else {
            local_50 = 0;
            iVar1 = tee_shm_get_pa(param_4[3],param_4[1],&local_50);
            if (iVar1 != 0) goto LAB_00105dec;
            lVar2 = local_50;
          }
          param_2[1] = lVar2;
        }
        else {
          pcVar3 = *(code **)(*(long *)(param_1 + 0x18) + 0x30);
          if (*(int *)(pcVar3 + -4) != -0xc9bc1cf) {
                    /* WARNING: Does not return */
            pcVar3 = (code *)SoftwareBreakpoint(0x8228,0x105de4);
            (*pcVar3)();
          }
          iVar1 = (*pcVar3)(param_2,param_4);
LAB_00105dec:
          if (iVar1 != 0) {
            _printk(&DAT_00101886,"optee_to_msg_param","optee_to_msg_param",*param_4,iVar1);
            goto LAB_00105e2c;
          }
        }
      }
      else {
        if (lVar2 != 0) {
          _printk(&DAT_00102b2f,"optee_to_msg_param","optee_to_msg_param");
          iVar1 = -0x16;
          goto LAB_00105e2c;
        }
        *param_2 = 0;
        param_2[1] = 0;
        param_2[2] = 0;
        param_2[3] = 0;
      }
      param_3 = param_3 + -1;
      param_4 = param_4 + 4;
      param_2 = param_2 + 4;
    } while (param_3 != 0);
  }
  iVar1 = 0;
LAB_00105e2c:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar1;
}


/* ==== FUNC optee_from_msg_param @ 00105e88 size=476 ==== */

int optee_from_msg_param(long param_1,ulong *param_2,long param_3,ulong *param_4)

{
  uint uVar1;
  long lVar2;
  int iVar3;
  code *pcVar4;
  ulong uVar5;
  ulong uVar6;
  long local_60;
  long local_58;
  
  lVar2 = sp_el0;
  local_58 = *(long *)(lVar2 + 0x620);
  if (param_3 != 0) {
    do {
      uVar5 = *param_4;
      uVar1 = (uint)uVar5 & 0xff;
      switch(uVar5 & 0xff) {
      case 0:
        *param_2 = 0;
        param_2[1] = 0;
        param_2[2] = 0;
        goto LAB_00105fd8;
      case 1:
      case 2:
      case 3:
        *param_2 = uVar5 & 0xff;
        param_2[1] = param_4[1];
        param_2[2] = param_4[2];
        param_2[3] = param_4[3];
        break;
      default:
        _printk(&DAT_001018b4,"optee_from_msg_param","optee_from_msg_param");
        iVar3 = -0x16;
        goto LAB_00105fe4;
      case 5:
      case 6:
      case 7:
        pcVar4 = *(code **)(*(long *)(param_1 + 0x18) + 0x28);
        if (*(int *)(pcVar4 + -4) != 0x6a65284a) {
                    /* WARNING: Does not return */
          pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x105f04);
          (*pcVar4)();
        }
        (*pcVar4)(param_1,param_2,uVar1,param_4);
        break;
      case 9:
      case 10:
      case 0xb:
        *param_2 = (ulong)(uVar1 - 4);
        param_2[2] = param_4[2];
        uVar5 = param_4[3];
        if (uVar5 != 0) {
          local_60 = 0;
          iVar3 = tee_shm_get_pa(uVar5,0,&local_60);
          if (iVar3 == 0) {
            uVar6 = param_4[1];
            param_2[3] = uVar5;
            param_2[1] = uVar6 - local_60;
            if ((param_2[2] == 0) ||
               (iVar3 = tee_shm_get_pa(uVar5,(uVar6 - local_60) + param_2[2] + -1,0), iVar3 == 0))
            break;
          }
          _printk(&DAT_00101353,"optee_from_msg_param","optee_from_msg_param",iVar3);
          goto LAB_00105fe4;
        }
        param_2[1] = 0;
LAB_00105fd8:
        param_2[3] = 0;
      }
      param_3 = param_3 + -1;
      param_2 = param_2 + 4;
      param_4 = param_4 + 4;
    } while (param_3 != 0);
  }
  iVar3 = 0;
LAB_00105fe4:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC optee_get_version @ 00106068 size=36 ==== */

void optee_get_version(long param_1,undefined8 *param_2)

{
  undefined4 uVar1;
  
  uVar1 = 5;
  if (**(long **)(param_1 + 200) == param_1) {
    uVar1 = 1;
  }
  *param_2 = 0x100000001;
  *(undefined4 *)(param_2 + 1) = uVar1;
  return;
}


/* ==== FUNC optee_open @ 00106090 size=32 ==== */

void optee_open(undefined8 param_1)

{
  optee_open_common(param_1,1);
  return;
}


/* ==== FUNC optee_shm_register @ 001060b4 size=68 ==== */

void optee_shm_register(long *param_1)

{
  code *pcVar1;
  
  pcVar1 = *(code **)(*(long *)(*(long *)(*param_1 + 200) + 0x18) + 0x38);
  if (*(int *)(pcVar1 + -4) != 0x50840db3) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x1060e8);
    (*pcVar1)();
  }
  (*pcVar1)();
  return;
}


/* ==== FUNC optee_shm_unregister @ 001060fc size=68 ==== */

void optee_shm_unregister(long *param_1)

{
  code *pcVar1;
  
  pcVar1 = *(code **)(*(long *)(*(long *)(*param_1 + 200) + 0x18) + 0x40);
  if (*(int *)(pcVar1 + -4) != -0x56583a09) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x106130);
    (*pcVar1)();
  }
  (*pcVar1)();
  return;
}


/* ==== FUNC optee_shm_unregister_supp @ 00106144 size=68 ==== */

void optee_shm_unregister_supp(long *param_1)

{
  code *pcVar1;
  
  pcVar1 = *(code **)(*(long *)(*(long *)(*param_1 + 200) + 0x18) + 0x48);
  if (*(int *)(pcVar1 + -4) != -0x56583a09) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x106178);
    (*pcVar1)();
  }
  (*pcVar1)();
  return;
}


/* ==== FUNC optee_enumerate_devices @ 0010618c size=808 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

ulong optee_enumerate_devices(undefined4 param_1)

{
  undefined8 uVar1;
  long lVar2;
  int iVar3;
  uint uVar4;
  ulong uVar5;
  ulong uVar6;
  undefined8 *puVar7;
  undefined8 *puVar8;
  ulong uVar9;
  undefined4 local_140;
  undefined4 uStack_13c;
  undefined8 local_138;
  undefined8 uStack_130;
  undefined8 local_128;
  undefined8 uStack_120;
  undefined8 local_118;
  undefined8 local_110;
  ulong local_108;
  undefined8 local_100;
  ulong uStack_f8;
  undefined8 local_f0;
  undefined8 uStack_e8;
  ulong local_e0;
  ulong uStack_d8;
  undefined8 local_d0;
  undefined8 uStack_c8;
  undefined8 local_c0;
  undefined8 uStack_b8;
  undefined8 local_b0;
  undefined8 uStack_a8;
  undefined8 local_a0;
  undefined8 uStack_98;
  undefined8 local_90;
  undefined8 uStack_88;
  undefined8 local_80;
  undefined8 uStack_78;
  long local_70;
  
  lVar2 = sp_el0;
  local_70 = *(long *)(lVar2 + 0x620);
  local_100 = 0;
  uStack_f8 = 0;
  local_110 = 0;
  local_108 = 0;
  local_118 = 0;
  uVar5 = tee_client_open_context(0,optee_ctx_match,0,0);
  if (uVar5 < 0xfffffffffffff001) {
    local_108 = local_108 & 0xffffffff00000000;
    uStack_f8 = uStack_f8 & 0xffffffff;
    local_128 = DAT_001039c8;
    uStack_120 = DAT_001039d0;
    iVar3 = tee_client_open_session(uVar5,&local_128,0);
    puVar8 = (undefined8 *)0x0;
    if ((-1 < iVar3) && (local_100._4_4_ == 0)) {
      local_138 = 0;
      local_d0 = 0;
      uStack_c8 = 0;
      uStack_13c = (undefined4)local_100;
      uStack_130 = 0x400000000;
      local_c0 = 0;
      uStack_b8 = 0;
      local_b0 = 0;
      uStack_a8 = 0;
      local_a0 = 0;
      uStack_98 = 0;
      local_90 = 0;
      uStack_88 = 0;
      local_80 = 0;
      uStack_78 = 0;
      local_e0 = 0;
      uStack_d8 = 0;
      local_f0 = 6;
      uStack_e8 = 0;
      local_140 = param_1;
      iVar3 = tee_client_invoke_func(uVar5,&local_140,&local_f0);
      if ((iVar3 < 0) || ((local_138._4_4_ != -0xfff0 && (local_138._4_4_ != 0)))) {
        _printk(&DAT_001022ce,"get_devices");
        puVar8 = (undefined8 *)0xffffffea;
      }
      else {
        uVar9 = local_e0 & 0xffffffff;
        puVar8 = (undefined8 *)0x0;
        if (uVar9 != 0) {
          uVar6 = tee_shm_alloc(uVar5,uVar9,3);
          if (uVar6 < 0xfffffffffffff001) {
            local_138 = 0;
            local_d0 = 0;
            uStack_c8 = 0;
            uStack_13c = (undefined4)local_100;
            uStack_130 = 0x400000000;
            local_c0 = 0;
            uStack_b8 = 0;
            local_b0 = 0;
            uStack_a8 = 0;
            local_a0 = 0;
            uStack_98 = 0;
            local_90 = 0;
            uStack_88 = 0;
            local_80 = 0;
            uStack_78 = 0;
            local_f0 = 6;
            uStack_e8 = 0;
            local_140 = param_1;
            local_e0 = uVar9;
            uStack_d8 = uVar6;
            iVar3 = tee_client_invoke_func(uVar5,&local_140,&local_f0);
            uVar9 = local_e0;
            if ((iVar3 < 0) || ((local_138._4_4_ != -0xfff0 && (local_138._4_4_ != 0)))) {
              _printk(&DAT_001022ce,"get_devices");
              puVar8 = (undefined8 *)0xffffffea;
            }
            else {
              puVar8 = (undefined8 *)tee_shm_get_va(uVar6,0);
              if (puVar8 < (undefined8 *)0xfffffffffffff001) {
                if ((uVar9 & 0xfffffff0) != 0) {
                  uVar9 = uVar9 >> 4 & 0xfffffff;
                  do {
                    puVar7 = (undefined8 *)kmalloc_trace(_snprintf,0xdc0,0x3b8);
                    if (puVar7 == (undefined8 *)0x0) {
                      puVar8 = (undefined8 *)0xfffffff4;
                      goto LAB_00106434;
                    }
                    puVar7[0x12] = &tee_bus_type;
                    puVar7[0x6a] = optee_release_device;
                    iVar3 = dev_set_name(puVar7 + 2,"optee-ta-%pUb",puVar8);
                    if (iVar3 != 0) {
                      puVar8 = (undefined8 *)0xfffffff4;
LAB_001063c0:
                      kfree(puVar7);
                      goto LAB_00106434;
                    }
                    uVar1 = puVar8[1];
                    *puVar7 = *puVar8;
                    puVar7[1] = uVar1;
                    uVar4 = device_register(puVar7 + 2);
                    if (uVar4 != 0) {
                      puVar8 = (undefined8 *)(ulong)uVar4;
                      _printk(&DAT_00103605,"optee_register_device",puVar8);
                      goto LAB_001063c0;
                    }
                    uVar9 = uVar9 - 1;
                    puVar8 = puVar8 + 2;
                  } while (uVar9 != 0);
                }
                puVar8 = (undefined8 *)0x0;
              }
              else {
                _printk(&DAT_0010137b,"__optee_enumerate_devices");
              }
            }
LAB_00106434:
            tee_shm_put(uVar6);
          }
          else {
            _printk(&DAT_00102725,"__optee_enumerate_devices");
            puVar8 = (undefined8 *)(uVar6 & 0xffffffff);
          }
        }
      }
      tee_client_close_session(uVar5,local_100 & 0xffffffff);
    }
    teedev_close_context(uVar5);
  }
  else {
    puVar8 = (undefined8 *)0xffffffed;
  }
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_70) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return (ulong)puVar8 & 0xffffffff;
}


/* ==== FUNC optee_unregister_devices @ 001064b8 size=52 ==== */

void optee_unregister_devices(void)

{
  bus_for_each_dev(&tee_bus_type,0,0,__optee_unregister_device);
  return;
}


/* ==== FUNC __optee_unregister_device @ 001064f0 size=80 ==== */

undefined8 __optee_unregister_device(undefined8 *param_1)

{
  int iVar1;
  char *__s1;
  
  __s1 = (char *)param_1[0xe];
  if (__s1 == (char *)0x0) {
    __s1 = (char *)*param_1;
  }
  iVar1 = strncmp(__s1,"optee-ta",8);
  if (iVar1 == 0) {
    device_unregister(param_1);
  }
  return 0;
}


/* ==== FUNC optee_ctx_match @ 00106544 size=16 ==== */

bool optee_ctx_match(int *param_1)

{
  return *param_1 == 1;
}


/* ==== FUNC optee_release_device @ 00106558 size=32 ==== */

void optee_release_device(long param_1)

{
  kfree(param_1 + -0x10);
  return;
}


/* ==== FUNC mitee_free_memory_sgt @ 0010657c size=216 ==== */

void mitee_free_memory_sgt(int param_1,undefined8 *param_2)

{
  int iVar1;
  ulong uVar2;
  int iVar3;
  ulong *puVar4;
  uint uVar5;
  
  iVar3 = 0;
  if (*(int *)((long)param_2 + 0xc) != 0) {
    puVar4 = (ulong *)*param_2;
    uVar5 = 0;
    do {
      if ((*puVar4 & 0xfffffffffffffffc) != 0) {
        uVar2 = (ulong)*(uint *)((long)puVar4 + 0xc) - 1;
        iVar1 = 0;
        if (0xfff < uVar2) {
          iVar1 = 0x40 - (int)LZCOUNT(uVar2 >> 0xc);
        }
        __free_pages(*puVar4 & 0xfffffffffffffffc,iVar1);
        iVar3 = *(int *)((long)puVar4 + 0xc) + iVar3;
      }
      uVar5 = uVar5 + 1;
      puVar4 = (ulong *)sg_next(puVar4);
    } while (uVar5 < *(uint *)((long)param_2 + 0xc));
  }
  if (iVar3 != param_1) {
    _printk(&DAT_00101100,iVar3,param_1);
  }
  sg_free_table(param_2);
  kfree(param_2);
  return;
}


/* ==== FUNC mitee_alloc_memory_sgt @ 00106658 size=784 ==== */

/* WARNING: Type propagation algorithm not settling */
/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_alloc_memory_sgt(ulong param_1,undefined8 *param_2)

{
  bool bVar1;
  uint uVar2;
  undefined8 uVar3;
  code *pcVar4;
  int iVar5;
  long lVar6;
  long *plVar7;
  undefined *puVar8;
  uint uVar9;
  long ******pppppplVar10;
  long ******pppppplVar11;
  long *******ppppppplVar12;
  long *******extraout_x9;
  ulong *puVar13;
  ulong uVar14;
  int iVar15;
  long *******ppppppplVar16;
  long *******local_78;
  long *******local_70;
  long local_68;
  
  lVar6 = sp_el0;
  local_68 = *(long *)(lVar6 + 0x620);
  param_1 = param_1 & 0xffffffff;
  iVar5 = 0;
  local_78 = (long *******)&local_78;
  local_70 = (long *******)&local_78;
  uVar9 = 9;
  do {
    uVar2 = 1 << (ulong)(uVar9 & 0x1f);
    uVar14 = -(ulong)(uVar2 >> 0x1f) & 0xfffff00000000000 | (ulong)uVar2 << 0xc;
    if (uVar14 <= param_1) {
      do {
        uVar3 = tpidr_el1;
        lVar6 = __alloc_pages(uVar3,0xcc0,uVar9,0,0);
        if (lVar6 == 0) break;
        plVar7 = (long *)kvmalloc_node(0x20,0xcc0,0xffffffff);
        if (plVar7 == (long *)0x0) {
          puVar8 = &DAT_00102a20;
          goto LAB_00106864;
        }
        ppppppplVar12 = (long *******)(plVar7 + 2);
        *plVar7 = lVar6;
        *(uint *)(plVar7 + 1) = uVar9;
        if ((local_70 == ppppppplVar12) || ((long ********)*local_70 != &local_78)) {
          __list_add_valid_or_report(ppppppplVar12,local_70,&local_78);
        }
        else {
          plVar7[2] = (long)&local_78;
          plVar7[3] = (long)local_70;
          *local_70 = (long ******)ppppppplVar12;
          local_70 = ppppppplVar12;
        }
        iVar15 = (int)param_1;
        param_1 = (ulong)(uint)(iVar15 - (int)((ulong)uVar2 << 0xc));
        iVar5 = iVar5 + 1;
      } while (uVar14 <= uVar2 * -0x1000 + iVar15);
    }
    bVar1 = uVar9 != 0;
    uVar9 = uVar9 - 1;
  } while (bVar1);
  if ((int)param_1 == 0) {
    plVar7 = (long *)kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0x10);
    if (plVar7 == (long *)0x0) {
      puVar8 = &DAT_00101148;
LAB_00106864:
      _printk(puVar8);
      goto LAB_00106868;
    }
    iVar5 = sg_alloc_table(plVar7,iVar5,0xcc0);
    if (iVar5 == 0) {
      puVar13 = (ulong *)*plVar7;
      ppppppplVar12 = local_78;
      while ((long ********)ppppppplVar12 != &local_78) {
        pppppplVar10 = ppppppplVar12[-2];
        if (((ulong)pppppplVar10 & 3) != 0) {
                    /* WARNING: Does not return */
          pcVar4 = (code *)SoftwareBreakpoint(0x800,0x106968);
          (*pcVar4)();
        }
        uVar9 = *(uint *)(ppppppplVar12 + -1);
        ppppppplVar16 = (long *******)*ppppppplVar12;
        *puVar13 = *puVar13 & 3 | (ulong)pppppplVar10;
        *(undefined4 *)(puVar13 + 1) = 0;
        *(int *)((long)puVar13 + 0xc) = 0x1000 << (ulong)(uVar9 & 0x1f);
        puVar13 = (ulong *)sg_next(puVar13);
        pppppplVar10 = ppppppplVar12[1];
        if (((long *******)*pppppplVar10 == ppppppplVar12) &&
           (pppppplVar11 = *ppppppplVar12, (long *******)pppppplVar11[1] == ppppppplVar12)) {
          pppppplVar11[1] = (long *****)pppppplVar10;
          *pppppplVar10 = (long *****)pppppplVar11;
        }
        else {
          __list_del_entry_valid_or_report(ppppppplVar12);
        }
        *ppppppplVar12 = (long ******)0xdead000000000100;
        ppppppplVar12[1] = (long ******)0xdead000000000122;
        kfree(ppppppplVar12 + -2);
        ppppppplVar12 = ppppppplVar16;
      }
      if (puVar13 != (ulong *)0x0) {
        _printk(&DAT_0010274d);
      }
      iVar5 = 0;
      *param_2 = plVar7;
      goto LAB_001068e0;
    }
    _printk(&DAT_001013a4,iVar5);
    ppppppplVar12 = local_78;
  }
  else {
    _printk(&DAT_0010230d);
LAB_00106868:
    iVar5 = -0xc;
    ppppppplVar12 = local_78;
  }
  while ((long ********)ppppppplVar12 != &local_78) {
    ppppppplVar16 = (long *******)*ppppppplVar12;
    pppppplVar10 = ppppppplVar12[1];
    if (((long *******)*pppppplVar10 == ppppppplVar12) &&
       ((long *******)ppppppplVar16[1] == ppppppplVar12)) {
      ppppppplVar16[1] = pppppplVar10;
      *pppppplVar10 = (long *****)ppppppplVar16;
    }
    else {
      __list_del_entry_valid_or_report(ppppppplVar12);
      ppppppplVar12 = extraout_x9;
    }
    *ppppppplVar12 = (long ******)0xdead000000000100;
    ppppppplVar12[1] = (long ******)0xdead000000000122;
    __free_pages(ppppppplVar12[-2],*(undefined4 *)(ppppppplVar12 + -1));
    kfree(ppppppplVar12 + -2);
    ppppppplVar12 = ppppppplVar16;
  }
LAB_001068e0:
  lVar6 = sp_el0;
  if (*(long *)(lVar6 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar5;
}


/* ==== FUNC mitee_memlog_probe @ 00106970 size=736 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_memlog_probe(long param_1)

{
  long lVar1;
  int iVar2;
  long *plVar3;
  void *__s;
  undefined *puVar4;
  long lVar5;
  code *pcVar6;
  ulong uVar7;
  size_t __n;
  long *plVar8;
  long local_b0;
  long local_a8;
  undefined8 uStack_a0;
  undefined8 local_98;
  undefined8 uStack_90;
  undefined8 local_88;
  undefined8 uStack_80;
  undefined8 local_78;
  void *pvStack_70;
  ulong local_68;
  size_t sStack_60;
  long local_58;
  
  lVar1 = optee_svc_llvm_14233887936207460298;
  lVar5 = sp_el0;
  local_58 = *(long *)(lVar5 + 0x620);
  local_98 = 0;
  uStack_90 = 0;
  local_a8 = 0;
  uStack_a0 = 0;
  local_b0 = 0xb;
  plVar3 = (long *)kmalloc_trace(___init_waitqueue_head,0xdc0,0x180);
  if (plVar3 == (long *)0x0) {
LAB_001069d0:
    iVar2 = -0xc;
  }
  else {
    lVar5 = *(long *)(param_1 + 0x70);
    *(undefined4 *)(plVar3 + 4) = 0;
    plVar3[6] = 0;
    *plVar3 = param_1 + 0x10;
    plVar3[1] = lVar5;
    read_b_buf = 0;
    pcVar6 = *(code **)(*(long *)(lVar1 + 0x18) + 0x20);
    if (*(int *)(pcVar6 + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
      pcVar6 = (code *)SoftwareBreakpoint(0x8228,0x106a50);
      (*pcVar6)();
    }
    iVar2 = (*pcVar6)(&local_b0);
    if (iVar2 == 0) {
      uVar7 = local_b0 + 0xfffU & 0xfffffffffffff000;
      __n = (local_a8 + local_b0 & 0xfffffffffffff000U) - uVar7;
      _printk(&DAT_00102578,"mitee_memlog_probe",uVar7,__n);
      __s = (void *)memremap(uVar7,__n,1);
      if (__s == (void *)0x0) {
        _printk(&DAT_00101d9e,"mitee_memlog_probe");
        iVar2 = -0xe;
      }
      else {
        memset(__s,0,__n);
        lVar5 = optee_svc_llvm_14233887936207460298;
        plVar8 = plVar3 + 0xd;
        *plVar8 = (long)mitee_memlog_call_notify;
        plVar3[5] = (long)__s;
        if (lVar5 == 0) {
          _printk(&DAT_001034ce,"mitee_call_notifier_register");
          iVar2 = -0xe;
        }
        else {
          iVar2 = atomic_notifier_chain_register(lVar5 + 0x1b8,plVar8);
          if (-1 < iVar2) {
            __init_waitqueue_head(plVar3 + 8,"&s->mitee_log_wq",&mitee_memlog_probe___key);
            *(undefined4 *)(plVar3 + 0xb) = 0;
            *(undefined4 *)((long)plVar3 + 0x5c) = 1;
            *(long **)(param_1 + 0xa8) = plVar3;
            lVar5 = proc_create_data("mitee_log",0x124,0,&mitee_memlog_fops,plVar3);
            plVar3[2] = lVar5;
            if (lVar5 == 0) {
              puVar4 = &DAT_00102021;
            }
            else {
              lVar5 = proc_create_data("mitee_log_key",0x124,0,&mitee_memlog_key_fops,plVar3);
              plVar3[3] = lVar5;
              if (lVar5 != 0) {
                local_78 = 0;
                local_88 = 0x474f4c454554494d;
                uStack_80 = 0;
                pvStack_70 = __s;
                local_68 = uVar7;
                sStack_60 = __n;
                iVar2 = msm_minidump_add_region(&local_88);
                if (iVar2 < 0) {
                  _printk(&DAT_00101dc9,"add_log_memory_to_dump_region",
                          "add_log_memory_to_dump_region","MITEELOG");
                }
                iVar2 = 0;
                goto LAB_001069d4;
              }
              puVar4 = &DAT_00102351;
            }
            _printk(puVar4,"mitee_memlog_probe");
            goto LAB_001069d0;
          }
        }
        _dev_err(param_1 + 0x10,"failed to register mitee call notifier\n");
        mitee_call_notifier_unregister(plVar8);
      }
    }
    else {
      _printk(&DAT_00101956,"mitee_memlog_probe",iVar2);
      iVar2 = -5;
    }
    kfree(plVar3);
  }
LAB_001069d4:
  lVar5 = sp_el0;
  if (*(long *)(lVar5 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar2;
}


/* ==== FUNC mitee_memlog_call_notify @ 00106c54 size=108 ==== */

undefined8 mitee_memlog_call_notify(long param_1,long param_2)

{
  char cVar1;
  bool bVar2;
  int *piVar3;
  undefined8 uVar4;
  
  if (param_2 == 1) {
    piVar3 = (int *)(param_1 + -0x10);
    Hint_Prefetch(piVar3,2,0,1);
    do {
      cVar1 = '\x01';
      bVar2 = (bool)ExclusiveMonitorPass(piVar3,0x10);
      if (bVar2) {
        *piVar3 = *piVar3 + 1;
        cVar1 = ExclusiveMonitorsStatus();
      }
    } while (cVar1 != '\0');
    uVar4 = 1;
    __wake_up(param_1 + -0x28,1,1,0);
  }
  else {
    uVar4 = 0;
  }
  return uVar4;
}


/* ==== FUNC mitee_call_notifier_unregister @ 00106ccc size=72 ==== */

void mitee_call_notifier_unregister(undefined8 param_1)

{
  if (optee_svc_llvm_14233887936207460298 == 0) {
    _printk(&DAT_001034ce,"mitee_call_notifier_unregister");
  }
  else {
    atomic_notifier_chain_unregister(optee_svc_llvm_14233887936207460298 + 0x1b8,param_1);
  }
  return;
}


/* ==== FUNC mitee_memlog_remove @ 00106d18 size=116 ==== */

undefined8 mitee_memlog_remove(long param_1)

{
  long lVar1;
  
  lVar1 = *(long *)(param_1 + 0xa8);
  if (lVar1 != 0) {
    proc_remove(*(undefined8 *)(lVar1 + 0x10));
    proc_remove(*(undefined8 *)(lVar1 + 0x18));
    if (optee_svc_llvm_14233887936207460298 == 0) {
      _printk(&DAT_001034ce,"mitee_call_notifier_unregister");
    }
    else {
      atomic_notifier_chain_unregister(optee_svc_llvm_14233887936207460298 + 0x1b8,lVar1 + 0x68);
    }
    kfree(lVar1);
  }
  return 0;
}


/* ==== FUNC mitee_memlog_open @ 00106d90 size=56 ==== */

void mitee_memlog_open(long param_1)

{
  int iVar1;
  long lVar2;
  
  lVar2 = *(long *)(param_1 + 0x2b8);
  iVar1 = nonseekable_open();
  if (iVar1 == 0) {
    *(undefined4 *)(lVar2 + 0x60) = *(undefined4 *)(lVar2 + 0x58);
  }
  return;
}


/* ==== FUNC mitee_memlog_read @ 00106dd0 size=1236 ==== */

long mitee_memlog_read(long param_1,undefined8 param_2,uint param_3)

{
  uint uVar1;
  int iVar2;
  char cVar3;
  bool bVar4;
  uint uVar5;
  code *pcVar6;
  long lVar7;
  long lVar8;
  uint uVar9;
  ulong uVar10;
  uint uVar11;
  ulong uVar12;
  int *piVar13;
  long lVar14;
  uint uVar15;
  uint uVar16;
  uint uVar17;
  
  lVar14 = *(long *)(*(long *)(param_1 + 0xb8) + 0x2b8);
  piVar13 = (int *)(lVar14 + 0x5c);
  Hint_Prefetch(piVar13,2,0,1);
  do {
    iVar2 = *piVar13;
    cVar3 = '\x01';
    bVar4 = (bool)ExclusiveMonitorPass(piVar13,0x10);
    if (bVar4) {
      *piVar13 = 0;
      cVar3 = ExclusiveMonitorsStatus();
    }
  } while (cVar3 != '\0');
  DataMemoryBarrier(2,3);
  if (iVar2 == 0) {
    return 0;
  }
  piVar13 = *(int **)(lVar14 + 0x28);
  uVar16 = piVar13[2] - ((uint)piVar13[2] >> 1 & 0x55555555);
  uVar16 = (uVar16 & 0x33333333) + (uVar16 >> 2 & 0x33333333);
  if ((uVar16 + (uVar16 >> 4) & 0xf0f0f0f) * 0x1010101 >> 0x18 != 1) {
                    /* WARNING: Does not return */
    pcVar6 = (code *)SoftwareBreakpoint(0x800,0x10728c);
    (*pcVar6)();
  }
  if ((read_b_buf & 1) == 0) {
    uVar16 = *(uint *)(lVar14 + 0x34);
    uVar15 = piVar13[4];
    DataSynchronizationBarrier(3,1,0);
    iVar2 = piVar13[3];
    if ((uint)piVar13[5] < iVar2 - uVar16) {
      _printk(&DAT_00102052,"do_mitee_memlog_read");
      uVar16 = iVar2 - piVar13[5];
    }
    uVar5 = uVar15 - uVar16;
    if ((uVar15 < uVar16) && (uVar5 < ~uVar16)) {
      *(uint *)(lVar14 + 0x34) = uVar15;
      uVar17 = 0xfffffff2;
      goto LAB_0010724c;
    }
    if (*(int *)(lVar14 + 0x34) == *(int *)(*(long *)(lVar14 + 0x28) + 0x10)) {
      uVar17 = 0;
      read_b_buf = 1;
      goto LAB_0010724c;
    }
    if ((int)param_3 <= (int)uVar5) {
      uVar5 = param_3;
    }
    uVar1 = uVar5 + 0xff;
    if (-1 < (int)uVar5) {
      uVar1 = uVar5;
    }
    uVar1 = (uVar1 & 0xffffff00) + 0x100;
    lVar7 = __kmalloc((long)(int)uVar1,0xdc0);
    if (lVar7 == 0) goto LAB_00107120;
    if (uVar15 == uVar16) {
      uVar16 = uVar15;
      uVar17 = 0;
    }
    else {
      uVar17 = 0;
      do {
        uVar9 = uVar15 - uVar16;
        if (0xfe < uVar9) {
          uVar9 = 0xff;
        }
        if (uVar9 == 0) {
          uVar12 = 0;
          uVar9 = 0;
        }
        else {
          lVar8 = *(long *)(lVar14 + 0x28);
          iVar2 = *(int *)(lVar8 + 0x14);
          uVar10 = 0;
          do {
            uVar12 = uVar10 + 1;
            cVar3 = *(char *)(lVar8 + 0x3cb +
                             (ulong)*(uint *)(lVar8 + 8) +
                             (ulong)(uVar16 + (int)uVar10 & iVar2 - 1U));
            *(char *)(lVar14 + 0x80 + uVar10) = cVar3;
            if (uVar9 <= uVar12) break;
            uVar10 = uVar12;
          } while (cVar3 != '\n');
          uVar9 = (uint)uVar12;
          if (0xff < uVar9) goto LAB_001072ac;
        }
        uVar11 = uVar9 + uVar17;
        *(undefined1 *)(lVar14 + uVar12 + 0x80) = 0;
        DataSynchronizationBarrier(3,1,0);
        if ((int)uVar5 < (int)uVar11) goto LAB_00107200;
        uVar12 = 0;
        if (uVar17 <= uVar1) {
          uVar12 = (long)(int)uVar1 - (long)(int)uVar17;
        }
        if (uVar12 < uVar9) goto LAB_001072a0;
        memcpy((void *)(lVar7 + (int)uVar17),(void *)(lVar14 + 0x80),(ulong)uVar9);
        uVar16 = uVar9 + uVar16;
        uVar17 = uVar11;
      } while (uVar16 != uVar15);
      uVar16 = uVar15;
    }
LAB_00107200:
    if ((int)uVar17 < 0) {
                    /* WARNING: Does not return */
      pcVar6 = (code *)SoftwareBreakpoint(0x800,0x10729c);
      (*pcVar6)();
    }
    __check_object_size(lVar7,(long)(int)uVar17,1);
    lVar8 = _copy_to_user(param_2,lVar7,(long)(int)uVar17);
    if (lVar8 == 0) {
      kfree(lVar7);
      *(uint *)(lVar14 + 0x34) = uVar16;
      goto LAB_0010724c;
    }
  }
  else {
    uVar16 = *(uint *)(lVar14 + 0x30);
    uVar15 = piVar13[1];
    DataSynchronizationBarrier(3,1,0);
    iVar2 = *piVar13;
    if ((uint)piVar13[2] < iVar2 - uVar16) {
      _printk(&DAT_00102052,"do_mitee_memlog_read");
      uVar16 = iVar2 - piVar13[2];
    }
    uVar5 = uVar15 - uVar16;
    if ((uVar15 < uVar16) && (uVar5 < ~uVar16)) {
      *(uint *)(lVar14 + 0x30) = uVar15;
      uVar17 = 0xfffffff2;
      goto LAB_0010724c;
    }
    if (*(int *)(lVar14 + 0x30) == *(int *)(*(long *)(lVar14 + 0x28) + 4)) {
      uVar17 = 0;
      goto LAB_0010724c;
    }
    if ((int)param_3 <= (int)uVar5) {
      uVar5 = param_3;
    }
    uVar1 = uVar5 + 0xff;
    if (-1 < (int)uVar5) {
      uVar1 = uVar5;
    }
    uVar1 = (uVar1 & 0xffffff00) + 0x100;
    lVar7 = __kmalloc((long)(int)uVar1,0xdc0);
    if (lVar7 == 0) {
LAB_00107120:
      uVar17 = 0xfffffff4;
      goto LAB_0010724c;
    }
    if (uVar15 == uVar16) {
      uVar17 = 0;
    }
    else {
      uVar9 = 0;
      do {
        uVar17 = uVar15 - uVar16;
        if (0xfe < uVar17) {
          uVar17 = 0xff;
        }
        if (uVar17 == 0) {
          uVar12 = 0;
          uVar11 = 0;
        }
        else {
          lVar8 = *(long *)(lVar14 + 0x28);
          iVar2 = *(int *)(lVar8 + 8);
          uVar10 = 0;
          do {
            uVar12 = uVar10 + 1;
            cVar3 = *(char *)(lVar8 + 0x3cb + (ulong)(uVar16 + (int)uVar10 & iVar2 - 1U));
            *(char *)(lVar14 + 0x80 + uVar10) = cVar3;
            if (uVar17 <= uVar12) break;
            uVar10 = uVar12;
          } while (cVar3 != '\n');
          uVar11 = (uint)uVar12;
          if (0xff < uVar11) goto LAB_001072ac;
        }
        uVar17 = uVar11 + uVar9;
        *(undefined1 *)(lVar14 + uVar12 + 0x80) = 0;
        DataSynchronizationBarrier(3,1,0);
        if ((int)uVar5 < (int)uVar17) {
          uVar15 = uVar16;
          uVar17 = uVar9;
          break;
        }
        uVar12 = 0;
        if (uVar9 <= uVar1) {
          uVar12 = (long)(int)uVar1 - (long)(int)uVar9;
        }
        if (uVar12 < uVar11) goto LAB_001072a0;
        memcpy((void *)(lVar7 + (int)uVar9),(void *)(lVar14 + 0x80),(ulong)uVar11);
        uVar16 = uVar11 + uVar16;
        uVar9 = uVar17;
      } while (uVar16 != uVar15);
    }
    if ((int)uVar17 < 0) {
                    /* WARNING: Does not return */
      pcVar6 = (code *)SoftwareBreakpoint(0x800,0x107294);
      (*pcVar6)();
    }
    __check_object_size(lVar7,(long)(int)uVar17,1);
    lVar8 = _copy_to_user(param_2,lVar7,(long)(int)uVar17);
    if (lVar8 == 0) {
      kfree(lVar7);
      *(uint *)(lVar14 + 0x30) = uVar15;
      goto LAB_0010724c;
    }
  }
  kfree(lVar7);
  uVar17 = 0xfffffff2;
LAB_0010724c:
  *(undefined4 *)(lVar14 + 0x60) = *(undefined4 *)(lVar14 + 0x58);
  *(undefined4 *)(lVar14 + 0x5c) = 1;
  return (long)(int)uVar17;
LAB_001072a0:
  fortify_panic("memcpy");
LAB_001072ac:
                    /* WARNING: Does not return */
  pcVar6 = (code *)SoftwareBreakpoint(0x5512,0x1072b0);
  (*pcVar6)();
}


/* ==== FUNC mitee_memlog_release @ 001072cc size=8 ==== */

undefined8 mitee_memlog_release(void)

{
  return 0;
}


/* ==== FUNC mitee_memlog_poll @ 001072d8 size=144 ==== */

undefined4 mitee_memlog_poll(long param_1,undefined8 *param_2)

{
  undefined4 uVar1;
  code *pcVar2;
  long lVar3;
  
  lVar3 = *(long *)(*(long *)(param_1 + 0xb8) + 0x2b8);
  if (*(int *)(lVar3 + 0x30) == *(int *)(*(long *)(lVar3 + 0x28) + 4)) {
    if (((param_2 != (undefined8 *)0x0) && (lVar3 != -0x40)) &&
       (pcVar2 = (code *)*param_2, pcVar2 != (code *)0x0)) {
      if (*(int *)(pcVar2 + -4) != 0x7db4acb9) {
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x107334);
        (*pcVar2)();
      }
      (*pcVar2)();
    }
    uVar1 = 0;
    if (*(int *)(lVar3 + 0x60) != *(int *)(lVar3 + 0x58)) {
      uVar1 = 0x41;
    }
  }
  else {
    uVar1 = 0x41;
  }
  return uVar1;
}


/* ==== FUNC _copy_to_user @ 0010736c size=216 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

ulong _copy_to_user(ulong param_1,undefined8 param_2,ulong param_3)

{
  undefined8 uVar1;
  undefined8 *puVar2;
  ulong uVar3;
  
  puVar2 = (undefined8 *)sp_el0;
  if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
     (uVar3 = param_1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
    uVar3 = param_1 & (long)(param_1 << 8) >> 8;
  }
  if ((param_3 < 0x8000000001) && (uVar3 <= 0x8000000000 - param_3)) {
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      puVar2 = (undefined8 *)puVar2[1];
      uVar3 = ttbr1_el1;
      ttbr1_el1 = (ulong)puVar2 & 0xffff000000000000 | uVar3 & 0xffffffffffff;
      ttbr0_el1 = puVar2;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
    param_3 = __arch_copy_to_user(puVar2,param_1 & 0xff7fffffffffffff);
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      uVar3 = ttbr1_el1;
      ttbr0_el1 = (uVar3 & 0xffffffffffff) - 0x1000;
      ttbr1_el1 = uVar3 & 0xffffffffffff;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
  }
  return param_3;
}


/* ==== FUNC _copy_to_user @ 00107458 size=208 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long _copy_to_user(ulong param_1,undefined8 param_2,long param_3)

{
  undefined8 uVar1;
  undefined8 *puVar2;
  ulong uVar3;
  
  puVar2 = (undefined8 *)sp_el0;
  if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
     (uVar3 = param_1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
    uVar3 = param_1 & (long)(param_1 << 8) >> 8;
  }
  if (uVar3 <= 0x8000000000U - param_3) {
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      puVar2 = (undefined8 *)puVar2[1];
      uVar3 = ttbr1_el1;
      ttbr1_el1 = (ulong)puVar2 & 0xffff000000000000 | uVar3 & 0xffffffffffff;
      ttbr0_el1 = puVar2;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
    param_3 = __arch_copy_to_user(puVar2,param_1 & 0xff7fffffffffffff);
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      uVar3 = ttbr1_el1;
      ttbr0_el1 = (uVar3 & 0xffffffffffff) - 0x1000;
      ttbr1_el1 = uVar3 & 0xffffffffffff;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
  }
  return param_3;
}


/* ==== FUNC _copy_to_user @ 0010753c size=208 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long _copy_to_user(ulong param_1,undefined8 param_2,long param_3)

{
  undefined8 uVar1;
  undefined8 *puVar2;
  ulong uVar3;
  
  puVar2 = (undefined8 *)sp_el0;
  if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
     (uVar3 = param_1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
    uVar3 = param_1 & (long)(param_1 << 8) >> 8;
  }
  if (uVar3 <= 0x8000000000U - param_3) {
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      puVar2 = (undefined8 *)puVar2[1];
      uVar3 = ttbr1_el1;
      ttbr1_el1 = (ulong)puVar2 & 0xffff000000000000 | uVar3 & 0xffffffffffff;
      ttbr0_el1 = puVar2;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
    param_3 = __arch_copy_to_user(puVar2,param_1 & 0xff7fffffffffffff);
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      uVar3 = ttbr1_el1;
      ttbr0_el1 = (uVar3 & 0xffffffffffff) - 0x1000;
      ttbr1_el1 = uVar3 & 0xffffffffffff;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
  }
  return param_3;
}


/* ==== FUNC mitee_memlog_key_open @ 00107624 size=28 ==== */

void mitee_memlog_key_open(void)

{
  nonseekable_open();
  return;
}


/* ==== FUNC mitee_memlog_key_read @ 00107644 size=168 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 mitee_memlog_key_read(long param_1,undefined8 param_2)

{
  void *__dest;
  long lVar1;
  undefined8 uVar2;
  
  lVar1 = *(long *)(*(long *)(param_1 + 0xb8) + 0x2b8);
  __dest = (void *)kmalloc_trace(___init_waitqueue_head,0xdc0,0x159);
  if (__dest == (void *)0x0) {
    uVar2 = 0xfffffffffffffff4;
  }
  else {
    uVar2 = 0x159;
    memcpy(__dest,(void *)(*(long *)(lVar1 + 0x28) + 0x171),0x159);
    lVar1 = _copy_to_user(param_2,__dest,0x159);
    kfree(__dest);
    if (lVar1 != 0) {
      _printk(&DAT_00102d24,"mitee_memlog_key_read");
      uVar2 = 0xfffffffffffffff2;
    }
  }
  return uVar2;
}


/* ==== FUNC mitee_memlog_key_release @ 001076f0 size=8 ==== */

undefined8 mitee_memlog_key_release(void)

{
  return 0;
}


/* ==== FUNC mitee_memlog_key_poll @ 001076fc size=8 ==== */

undefined8 mitee_memlog_key_poll(void)

{
  return 0;
}


/* ==== FUNC mitee_smc_notify_init @ 00107708 size=12 ==== */

void mitee_smc_notify_init(undefined8 param_1)

{
  ctx_0_llvm_6596088374092623831 = param_1;
  return;
}


/* ==== FUNC mitee_smc_notify_connect @ 00107718 size=192 ==== */

int mitee_smc_notify_connect(undefined4 param_1,undefined4 param_2)

{
  int iVar1;
  long lVar2;
  code *pcVar3;
  int iVar4;
  undefined8 local_50;
  ulong uStack_48;
  undefined8 local_40;
  undefined8 local_38;
  undefined8 uStack_30;
  long local_28;
  
  lVar2 = sp_el0;
  local_28 = *(long *)(lVar2 + 0x620);
  uStack_48 = CONCAT44(param_1,param_2) & 0xffffffffff | 0x10000000000;
  local_38 = 0;
  uStack_30 = 0;
  local_50 = 0xd;
  local_40 = 0;
  if (*(int *)(*(code **)(ctx_0_llvm_6596088374092623831 + 0x20) + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
    pcVar3 = (code *)SoftwareBreakpoint(0x8228,0x107780);
    (*pcVar3)();
  }
  iVar4 = (**(code **)(ctx_0_llvm_6596088374092623831 + 0x20))(&local_50);
  iVar1 = (int)local_50;
  if (iVar4 != 0) {
    iVar1 = iVar4;
  }
  if (iVar1 == -1) {
    _printk(&DAT_00102b84);
  }
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar1;
}


/* ==== FUNC mitee_smc_notify_signal @ 001077dc size=192 ==== */

int mitee_smc_notify_signal(undefined4 param_1,undefined4 param_2,ulong param_3)

{
  long lVar1;
  code *pcVar2;
  int iVar3;
  undefined8 local_50;
  ulong uStack_48;
  ulong local_40;
  undefined8 local_38;
  undefined8 uStack_30;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_38 = 0;
  uStack_30 = 0;
  uStack_48 = CONCAT44(param_1,param_2) & 0xffffffffff | 0x1020000000000;
  local_50 = 0xd;
  local_40 = param_3 & 0xff;
  if (*(int *)(*(code **)(ctx_0_llvm_6596088374092623831 + 0x20) + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8229,0x107850);
    (*pcVar2)();
  }
  iVar3 = (**(code **)(ctx_0_llvm_6596088374092623831 + 0x20))(&local_50);
  if (iVar3 != 0) {
    _printk(&DAT_001013da);
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC mitee_smc_notify_data @ 001078a0 size=388 ==== */

undefined8 mitee_smc_notify_data(undefined4 param_1,undefined4 param_2,void *param_3,uint param_4)

{
  long lVar1;
  code *pcVar2;
  ulong __n;
  ulong uVar3;
  uint uVar4;
  uint uVar5;
  undefined8 local_a8;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  ulong uStack_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  long local_68;
  
  lVar1 = sp_el0;
  uVar4 = param_4 & 0xffff;
  local_68 = *(long *)(lVar1 + 0x620);
  if (0x17 < uVar4) {
    uVar4 = 0x18;
  }
  uVar5 = param_4 - uVar4;
  local_a0 = 0;
  local_98 = 0;
  local_a8 = 0;
  memcpy(&local_a8,param_3,(ulong)uVar4);
  uVar3 = CONCAT44(param_1,param_2) & 0xffffffffff;
  local_70 = local_98;
  uStack_88 = uVar3 | (ulong)param_4 << 0x30 | 0x40000000000;
  local_90 = 0xd;
  local_80 = local_a8;
  local_78 = local_a0;
  if (*(int *)(*(code **)(ctx_0_llvm_6596088374092623831 + 0x20) + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x107960);
    (*pcVar2)();
  }
  (**(code **)(ctx_0_llvm_6596088374092623831 + 0x20))(&local_90);
  if ((uVar5 & 0xffff) != 0) {
    do {
      uVar4 = uVar5 & 0xffff;
      if (0x17 < uVar4) {
        uVar4 = 0x18;
      }
      __n = (ulong)uVar4;
      uVar5 = uVar5 - uVar4;
      memcpy(&local_a8,(void *)((long)param_3 + (((ulong)param_4 & 0xffff) - (__n + (ushort)uVar5)))
             ,__n);
      uStack_88 = uVar3 | __n << 0x30 | 0x30000000000;
      local_78 = local_a0;
      local_70 = local_98;
      local_90 = 0xd;
      local_80 = local_a8;
      if (*(int *)(*(code **)(ctx_0_llvm_6596088374092623831 + 0x20) + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x1079dc);
        (*pcVar2)();
      }
      (**(code **)(ctx_0_llvm_6596088374092623831 + 0x20))(&local_90);
    } while ((uVar5 & 0xffff) != 0);
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return 0;
}


/* ==== FUNC mitee_msg_queue_init @ 00107a28 size=296 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 mitee_msg_queue_init(long *param_1)

{
  ulong uVar1;
  long lVar2;
  long lVar3;
  undefined8 uVar4;
  long lVar5;
  
  if (param_1 == (long *)0x0) {
    _printk(&DAT_00102ba8,"mitee_msg_queue_init");
    uVar4 = 0xffffffea;
  }
  else {
    lVar5 = alloc_pages_exact(0x3000,0xdc0);
    if (lVar5 == 0) {
      _printk(&DAT_0010385d,"mitee_msg_queue_init");
      uVar4 = 0xfffffff4;
    }
    else {
      lVar3 = (lVar5 << 8) >> 8;
      uVar1 = lVar3 + 0x8000000000;
      lVar2 = _memstart_addr + uVar1;
      if (uVar1 >> 0x26 != 0) {
        lVar2 = lVar3 - _kimage_voffset;
      }
      *param_1 = lVar2;
      param_1[1] = 0x100000003000;
      __mutex_init(param_1 + 10,"&queue->rx_buf.lock",&g_msgq_dev);
      param_1[0x10] = lVar5;
      param_1[0x11] = lVar5 + 0x1000;
      *(undefined8 *)(lVar5 + 0x10) = 0x10;
      __mutex_init(param_1 + 2,"&queue->tx_buf.lock",&g_msgq_dev);
      param_1[8] = lVar5 + 0x800;
      param_1[9] = lVar5 + 0x2000;
      *(undefined8 *)(lVar5 + 0x810) = 0x10;
      _printk(&DAT_001030cd,"mitee_msg_queue_init",*param_1,lVar5);
      uVar4 = 0;
    }
  }
  return uVar4;
}


/* ==== FUNC mitee_msg_queue_deinit @ 00107b54 size=108 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 mitee_msg_queue_deinit(long *param_1)

{
  undefined1 *puVar1;
  undefined8 uVar2;
  
  if (param_1 == (long *)0x0) {
    uVar2 = 0xffffffea;
    puVar1 = &DAT_00102ba8;
  }
  else {
    free_pages_exact(*param_1 - _memstart_addr | 0xffffff8000000000,(int)param_1[1]);
    uVar2 = 0;
    puVar1 = &DAT_00102d71;
  }
  _printk(puVar1,"mitee_msg_queue_deinit");
  return uVar2;
}


/* ==== FUNC mitee_msg_queue_register @ 00107bc4 size=220 ==== */

int mitee_msg_queue_register(void)

{
  long lVar1;
  int iVar2;
  code *pcVar3;
  undefined8 local_50;
  undefined8 uStack_48;
  ulong local_40;
  undefined8 local_38;
  undefined8 uStack_30;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_38 = 0;
  uStack_30 = 0;
  uStack_48 = *(undefined8 *)(optee_svc_llvm_14233887936207460298 + 0x1d8);
  local_50 = 0xc;
  local_40 = (ulong)*(uint *)(optee_svc_llvm_14233887936207460298 + 0x1e0);
  if (optee_svc_llvm_14233887936207460298 == 0) {
    _printk(&DAT_00102ba8,"mitee_msg_queue_register");
    iVar2 = -0x16;
  }
  else {
    pcVar3 = *(code **)(*(long *)(optee_svc_llvm_14233887936207460298 + 0x18) + 0x20);
    if (*(int *)(pcVar3 + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
      pcVar3 = (code *)SoftwareBreakpoint(0x8228,0x107c2c);
      (*pcVar3)();
    }
    iVar2 = (*pcVar3)(&local_50);
    if (iVar2 != 0) {
      _printk(&DAT_0010325d,"mitee_msg_queue_register",iVar2);
    }
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar2;
}


/* ==== FUNC mitee_task_list_init @ 00107ca4 size=84 ==== */

void mitee_task_list_init(long param_1)

{
  __mutex_init(param_1,"&task_list->lock",&g_msgq_dev);
  *(undefined8 *)(param_1 + 0x40) = 0;
  *(undefined8 *)(param_1 + 0x30) = 0x800000400000000;
  *(undefined8 *)(param_1 + 0x38) = 0;
  *(long *)(param_1 + 0x48) = param_1 + 0x48;
  *(long *)(param_1 + 0x50) = param_1 + 0x48;
  return;
}


/* ==== FUNC mitee_task_list_deinit @ 00107cfc size=32 ==== */

void mitee_task_list_deinit(long param_1)

{
  idr_destroy(param_1 + 0x30);
  return;
}


/* ==== FUNC mitee_task_alloc @ 00107d20 size=332 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 * mitee_task_alloc(long *param_1,int param_2,undefined8 param_3)

{
  long *plVar1;
  long lVar2;
  long *plVar3;
  int iVar4;
  undefined8 *puVar5;
  long *plVar6;
  long lVar7;
  
  lVar7 = *(long *)(*param_1 + 200);
  puVar5 = (undefined8 *)kmalloc_trace(_memstart_addr,0xdc0,0x50);
  if (puVar5 == (undefined8 *)0x0) {
    puVar5 = (undefined8 *)0xfffffffffffffff4;
  }
  else {
    *puVar5 = param_1;
    plVar1 = puVar5 + 1;
    puVar5[1] = plVar1;
    puVar5[2] = plVar1;
    *(undefined4 *)(puVar5 + 3) = 0;
    __init_swait_queue_head(puVar5 + 4,"&x->wait",&optee_svc_llvm_14233887936207460298);
    *(int *)((long)puVar5 + 0x44) = param_2;
    if (param_2 == 1) {
      lVar2 = lVar7 + 0x268;
      mutex_lock(lVar2);
      iVar4 = idr_alloc(lVar7 + 0x298,puVar5,1,0x7fffffff,0xcc0);
      *(int *)(puVar5 + 8) = iVar4;
      if (0 < iVar4) {
        puVar5[7] = param_3;
        plVar3 = (long *)(lVar7 + 0x2b0);
        *(undefined4 *)(puVar5 + 9) = 1;
        plVar6 = *(long **)(lVar7 + 0x2b8);
        if (((plVar1 == plVar3) || (plVar6 == plVar1)) || ((long *)*plVar6 != plVar3)) {
          __list_add_valid_or_report(plVar1);
        }
        else {
          *(long **)(lVar7 + 0x2b8) = plVar1;
          puVar5[1] = plVar3;
          puVar5[2] = plVar6;
          *plVar6 = (long)plVar1;
        }
        mutex_unlock(lVar2);
        return puVar5;
      }
      mutex_unlock(lVar2);
    }
    else {
      _printk(&DAT_00102ba8,"mitee_task_alloc");
    }
    puVar5 = (undefined8 *)0xffffffffffffffea;
  }
  return puVar5;
}


/* ==== FUNC mitee_task_free @ 00107e70 size=144 ==== */

void mitee_task_free(long *param_1,int param_2)

{
  long lVar1;
  long lVar2;
  long lVar3;
  
  lVar3 = *(long *)(*param_1 + 200);
  lVar1 = lVar3 + 0x268;
  mutex_lock(lVar1);
  lVar3 = lVar3 + 0x298;
  lVar2 = idr_find(lVar3,(long)param_2);
  if (lVar2 == 0) {
    _printk(&DAT_00102790,"mitee_task_free");
  }
  idr_remove(lVar3,(long)param_2);
  mutex_unlock(lVar1);
  kfree(lVar2);
  return;
}


/* ==== FUNC mitee_worker @ 00107f04 size=1996 ==== */

void mitee_worker(long param_1)

{
  uint uVar1;
  long lVar2;
  long *plVar3;
  void *__src;
  long lVar4;
  int *piVar5;
  undefined8 *puVar6;
  int iVar7;
  char cVar8;
  bool bVar9;
  code *pcVar10;
  int iVar11;
  long lVar12;
  undefined *puVar13;
  void *__src_00;
  undefined8 uVar14;
  ulong uVar15;
  long *plVar16;
  long *plVar17;
  ulong uVar18;
  ulong uVar19;
  undefined4 uVar20;
  long lVar21;
  long lVar22;
  long local_290;
  undefined8 local_288;
  undefined8 uStack_280;
  undefined8 local_278;
  undefined8 uStack_270;
  undefined8 local_268;
  undefined8 local_260;
  undefined8 local_258;
  undefined8 local_250;
  undefined8 local_248;
  undefined8 local_240;
  int local_238;
  undefined4 uStack_234;
  undefined4 uStack_230;
  undefined4 uStack_22c;
  undefined4 local_228;
  undefined4 uStack_224;
  undefined4 uStack_220;
  undefined4 uStack_21c;
  undefined4 local_218;
  undefined4 uStack_214;
  undefined8 uStack_210;
  undefined8 local_208;
  undefined8 uStack_200;
  undefined8 local_1f8;
  undefined8 uStack_1f0;
  undefined8 local_1e8;
  undefined8 uStack_1e0;
  undefined8 local_1d8;
  undefined8 uStack_1d0;
  undefined8 local_1c8;
  undefined8 uStack_1c0;
  undefined8 local_1b8;
  undefined8 uStack_1b0;
  undefined8 local_1a8;
  undefined8 uStack_1a0;
  undefined8 local_198;
  undefined8 uStack_190;
  undefined8 local_188;
  undefined8 uStack_180;
  undefined8 local_178;
  undefined8 uStack_170;
  undefined8 local_168;
  undefined8 uStack_160;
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
  undefined8 uStack_e0;
  undefined8 local_d8;
  undefined8 uStack_d0;
  undefined8 local_c8;
  undefined8 uStack_c0;
  undefined8 local_b8;
  undefined8 local_b0;
  undefined8 local_a8;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  undefined8 local_88;
  undefined4 local_80;
  undefined8 local_78;
  undefined8 uStack_70;
  
LAB_001086c0:
  piVar5 = (int *)(param_1 + 0x2d8);
  Hint_Prefetch(piVar5,2,0,1);
  do {
    iVar7 = *piVar5;
    cVar8 = '\x01';
    bVar9 = (bool)ExclusiveMonitorPass(piVar5,0x10);
    if (bVar9) {
      *piVar5 = iVar7 + 1;
      cVar8 = ExclusiveMonitorsStatus();
    }
  } while (cVar8 != '\0');
  DataMemoryBarrier(2,3);
  lVar2 = param_1 + 0x268;
  plVar3 = (long *)(param_1 + 0x2b0);
  __src = (void *)((long)&local_258 + 4);
  lVar4 = param_1 + 0x2e0;
LAB_00107f7c:
  do {
    if (plVar3 == (long *)*plVar3) {
      local_250 = 0;
      local_248 = 0;
      local_260 = 0;
      local_258 = 0;
      local_268 = 0;
      init_wait_entry(&local_268,1);
      lVar12 = prepare_to_wait_event(lVar4,&local_268,1);
      plVar16 = (long *)*plVar3;
      while (plVar3 == plVar16) {
        if (lVar12 != 0) {
          if ((int)lVar12 != -4) goto LAB_00107fec;
          _printk(&DAT_00102db3,"mitee_worker",iVar7 + 1);
          goto LAB_00107f7c;
        }
        schedule();
        lVar12 = prepare_to_wait_event(lVar4,&local_268,1);
        plVar16 = (long *)*plVar3;
      }
      finish_wait(lVar4,&local_268);
    }
LAB_00107fec:
    local_80 = 0;
    local_88 = 0;
    local_90 = 0;
    local_98 = 0;
    local_a0 = 0;
    local_a8 = 0;
    local_b0 = 0;
    local_b8 = 0;
    local_c8 = 0;
    uStack_c0 = 0;
    local_d8 = 0;
    uStack_d0 = 0;
    local_e8 = 0;
    uStack_e0 = 0;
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
    local_168 = 0;
    uStack_160 = 0;
    local_178 = 0;
    uStack_170 = 0;
    local_188 = 0;
    uStack_180 = 0;
    local_198 = 0;
    uStack_190 = 0;
    local_1a8 = 0;
    uStack_1a0 = 0;
    local_1b8 = 0;
    uStack_1b0 = 0;
    local_1c8 = 0;
    uStack_1c0 = 0;
    local_1d8 = 0;
    uStack_1d0 = 0;
    local_1e8 = 0;
    uStack_1e0 = 0;
    local_1f8 = 0;
    uStack_1f0 = 0;
    local_208 = 0;
    uStack_200 = 0;
    local_218 = 0;
    uStack_214 = 0;
    uStack_210 = 0;
    local_228 = 0;
    uStack_224 = 0;
    uStack_220 = 0;
    uStack_21c = 0;
    local_238 = 0;
    uStack_234 = 0;
    uStack_230 = 0;
    uStack_22c = 0;
    local_248 = 0;
    local_240 = 0;
    local_258 = 0;
    local_250 = 0;
    local_268 = 0;
    local_260 = 0;
    local_290 = 0x80000000;
    local_288 = 0;
    uStack_280 = 0;
    local_278 = 0;
    uStack_270 = 0;
    mutex_lock(lVar2);
    plVar16 = (long *)*plVar3;
    if ((plVar3 != plVar16) && (plVar16 != (long *)0x8)) {
      plVar17 = (long *)plVar16[1];
      if (((long *)*plVar17 == plVar16) && (lVar12 = *plVar16, *(long **)(lVar12 + 8) == plVar16)) {
        *(long **)(lVar12 + 8) = plVar17;
        *plVar17 = lVar12;
      }
      else {
        __list_del_entry_valid_or_report(plVar16);
      }
      *plVar16 = -0x2152ffffffffff00;
      plVar16[1] = -0x2152fffffffffede;
      mutex_unlock(lVar2);
      iVar11 = (int)plVar16[7];
      uVar20 = *(undefined4 *)((long)plVar16 + 0x3c);
      plVar17 = (long *)plVar16[-1];
      __src_00 = (void *)plVar16[6];
      local_78 = 0;
      uStack_70 = 0;
      if (__src_00 == (void *)0x0) {
        local_90 = 0;
        local_98 = 0;
        local_a0 = 0;
        local_a8 = 0;
        local_b0 = 0;
        local_b8 = 0;
        local_c8 = 0;
        uStack_c0 = 0;
        local_d8 = 0;
        uStack_d0 = 0;
        local_e8 = 0;
        uStack_e0 = 0;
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
        local_168 = 0;
        uStack_160 = 0;
      }
      else {
        uVar1 = *(int *)((long)__src_00 + 0x1c) * 0x20 + 0x20;
        if (0xec < uVar1) goto LAB_001086b4;
        memcpy(&local_168,__src_00,(ulong)uVar1);
      }
      ktime_get_real_ts64(&local_78);
      local_80 = 0;
      local_88 = local_78;
      *(undefined4 *)(plVar16 + 8) = 3;
      if (plVar17 != (long *)0x0) {
        do {
          local_80 = 0;
          lVar22 = *(long *)(*plVar17 + 200);
          lVar12 = lVar22 + 0x1e8;
          lVar21 = *(long *)(lVar22 + 0x220);
          local_88 = local_78;
          mutex_lock(lVar12);
          plVar16 = *(long **)(lVar22 + 0x218);
          uVar18 = plVar16[2];
          uVar15 = 0;
          if (uVar18 != 0) {
            uVar15 = (*plVar16 + 1U) / uVar18;
          }
          if ((*plVar16 + 1U) - uVar15 * uVar18 == plVar16[1]) {
            _printk(&DAT_0010363c,"mitee_msg_enqueue");
            mutex_unlock(lVar12);
            uVar15 = 0xfffffff0;
            goto LAB_001085e8;
          }
          puVar6 = (undefined8 *)(lVar21 + *plVar16 * 0x100);
          *puVar6 = 0x100004d49;
          *(undefined4 *)(puVar6 + 1) = 0;
          *(int *)((long)puVar6 + 0xc) = iVar11;
          *(undefined4 *)(puVar6 + 2) = uVar20;
          memcpy((void *)((long)puVar6 + 0x14),&local_168,0xec);
          plVar16 = *(long **)(lVar22 + 0x218);
          uVar18 = plVar16[2];
          uVar15 = 0;
          if (uVar18 != 0) {
            uVar15 = (*plVar16 + 1U) / uVar18;
          }
          *plVar16 = (*plVar16 + 1U) - uVar15 * uVar18;
          mutex_unlock(lVar12);
          while( true ) {
            optee_bm_timestamp();
            pcVar10 = *(code **)(*(long *)(param_1 + 0x18) + 0x20);
            if (*(int *)(pcVar10 + -4) != 0x41f869a8) {
                    /* WARNING: Does not return */
              pcVar10 = (code *)SoftwareBreakpoint(0x8228,0x1082a0);
              (*pcVar10)();
            }
            iVar11 = (*pcVar10)(&local_290);
            if (iVar11 != 0) goto LAB_00108674;
            atomic_notifier_call_chain(param_1 + 0x1b8,1,0);
            optee_bm_timestamp();
            if (local_290 != 2) break;
            local_290 = 0x80000002;
            local_288 = 0;
            uStack_280 = 0;
            local_278 = 0;
            uStack_270 = 0;
          }
          lVar21 = *(long *)(*plVar17 + 200);
          lVar12 = lVar21 + 0x228;
          lVar22 = *(long *)(lVar21 + 0x260);
          mutex_lock(lVar12);
          plVar16 = *(long **)(lVar21 + 600);
          if (plVar16[1] == *plVar16) {
            _printk(&DAT_00103730,"mitee_msg_dequeue");
            mutex_unlock(lVar12);
            puVar13 = &DAT_00102bec;
            uVar15 = 0xfffffff0;
            goto LAB_00108670;
          }
          memcpy(&local_268,(void *)(lVar22 + plVar16[1] * 0x100),0x100);
          puVar6 = (undefined8 *)(lVar22 + plVar16[1] * 0x100);
          *puVar6 = 0;
          puVar6[1] = 0;
          puVar6[2] = 0;
          puVar6[3] = 0;
          puVar6[4] = 0;
          puVar6[5] = 0;
          puVar6[6] = 0;
          puVar6[7] = 0;
          puVar6[8] = 0;
          puVar6[9] = 0;
          puVar6[10] = 0;
          puVar6[0xb] = 0;
          puVar6[0xc] = 0;
          puVar6[0xd] = 0;
          puVar6[0xe] = 0;
          puVar6[0xf] = 0;
          puVar6[0x10] = 0;
          puVar6[0x11] = 0;
          puVar6[0x12] = 0;
          puVar6[0x13] = 0;
          puVar6[0x14] = 0;
          puVar6[0x15] = 0;
          puVar6[0x16] = 0;
          puVar6[0x17] = 0;
          puVar6[0x18] = 0;
          puVar6[0x19] = 0;
          puVar6[0x1a] = 0;
          puVar6[0x1b] = 0;
          puVar6[0x1c] = 0;
          puVar6[0x1d] = 0;
          puVar6[0x1e] = 0;
          puVar6[0x1f] = 0;
          plVar16 = (long *)(*(long *)(lVar21 + 600) + 8);
          uVar19 = *(ulong *)(*(long *)(lVar21 + 600) + 0x10);
          uVar15 = *plVar16 + 1;
          uVar18 = 0;
          if (uVar19 != 0) {
            uVar18 = uVar15 / uVar19;
          }
          *plVar16 = uVar15 - uVar18 * uVar19;
          mutex_unlock(lVar12);
          if ((int)local_268 != 0x4d49) {
            puVar13 = &DAT_00102241;
LAB_0010863c:
            _printk(puVar13,"mitee_msg_unpack");
            puVar13 = &DAT_001024bc;
            uVar15 = 0xffffffea;
            goto LAB_00108670;
          }
          if (local_268._4_4_ != 1) {
            puVar13 = &DAT_0010280d;
            goto LAB_0010863c;
          }
          iVar11 = local_260._4_4_;
          uVar15 = local_258 & 0xffffffff;
          if ((int)local_258 != -0x7ffffffe) goto LAB_00108508;
          local_240 = CONCAT44(2,(undefined4)local_240);
          if (local_258._4_4_ == 7) {
            if (((local_238 == 1) && (CONCAT44(uStack_230,uStack_234) == 1)) &&
               (CONCAT44(uStack_220,uStack_224) != 0)) {
              if (CONCAT44(local_228,uStack_22c) - 1U < 2) {
                tee_shm_put(CONCAT44(uStack_220,uStack_224));
              }
              else {
                if (CONCAT44(local_228,uStack_22c) != 0) goto LAB_001084a0;
                optee_rpc_cmd_free_suppl(plVar17);
              }
              local_240 = local_240 & 0xffffffff00000000;
              goto LAB_001084a8;
            }
LAB_001084a0:
            uVar20 = 0xffff0006;
LAB_001084a4:
            local_240 = CONCAT44(local_240._4_4_,uVar20);
          }
          else if (local_258._4_4_ == 6) {
            if ((local_238 != 1) || (CONCAT44(uStack_230,uStack_234) != 1)) goto LAB_001084a0;
            lVar12 = CONCAT44(local_228,uStack_22c);
            if (lVar12 == 2) {
              uVar14 = 0x83;
LAB_001084f4:
              uVar15 = tee_shm_alloc(plVar17,CONCAT44(uStack_220,uStack_224),uVar14);
            }
            else {
              if (lVar12 == 1) {
                uVar14 = 0x81;
                goto LAB_001084f4;
              }
              if (lVar12 != 0) goto LAB_001084a0;
              uVar15 = optee_rpc_cmd_alloc_suppl(plVar17,CONCAT44(uStack_220,uStack_224));
            }
            if (0xfffffffffffff000 < uVar15) {
              uVar20 = 0xffff000c;
              goto LAB_001084a4;
            }
            uStack_234 = 10;
            uStack_230 = 0;
            uStack_22c = (undefined4)*(undefined8 *)(uVar15 + 8);
            local_228 = (undefined4)((ulong)*(undefined8 *)(uVar15 + 8) >> 0x20);
            uStack_224 = (undefined4)*(undefined8 *)(uVar15 + 0x18);
            uStack_220 = (undefined4)((ulong)*(undefined8 *)(uVar15 + 0x18) >> 0x20);
            uStack_21c = (undefined4)uVar15;
            local_218 = (undefined4)(uVar15 >> 0x20);
            local_240 = local_240 & 0xffffffff00000000;
          }
          else {
            optee_rpc_cmd(plVar17,*(undefined8 *)(*plVar17 + 200),__src);
          }
LAB_001084a8:
          local_78 = 0;
          uStack_70 = 0;
          if (__src == (void *)0x0) {
            local_90 = 0;
            local_98 = 0;
            local_a0 = 0;
            local_a8 = 0;
            local_b0 = 0;
            local_b8 = 0;
            local_c8 = 0;
            uStack_c0 = 0;
            local_d8 = 0;
            uStack_d0 = 0;
            local_e8 = 0;
            uStack_e0 = 0;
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
            local_168 = 0;
            uStack_160 = 0;
          }
          else {
            uVar1 = local_238 * 0x20 + 0x20;
            if (0xec < uVar1) goto LAB_001086b4;
            memcpy(&local_168,__src,(ulong)uVar1);
          }
          ktime_get_real_ts64(&local_78);
          local_290 = 0x80000000;
          uVar20 = 2;
          local_288 = 0;
          uStack_280 = 0;
          local_278 = 0;
          uStack_270 = 0;
        } while( true );
      }
      _printk(&DAT_00102ba8,"mitee_msg_enqueue");
      uVar15 = 0xffffffea;
LAB_001085e8:
      puVar13 = &DAT_00102dd6;
      goto LAB_00108670;
    }
    mutex_unlock(lVar2);
    _printk(&DAT_00102bc9,"mitee_yielding_call");
  } while( true );
LAB_00108508:
  if ((int)local_258 != -0x7fffffff) {
    puVar13 = &DAT_00102218;
LAB_00108670:
    _printk(puVar13,"mitee_yielding_call",uVar15);
LAB_00108674:
                    /* WARNING: Does not return */
    pcVar10 = (code *)SoftwareBreakpoint(0x800,0x108678);
    (*pcVar10)();
  }
  lVar12 = (long)local_260._4_4_;
  mutex_lock(lVar2);
  lVar12 = idr_find(param_1 + 0x298,lVar12);
  if (lVar12 == 0) {
    mutex_unlock(lVar2);
    _printk(&DAT_001027b3,"mitee_yielding_call");
                    /* WARNING: Does not return */
    pcVar10 = (code *)SoftwareBreakpoint(0x800,0x1086b4);
    (*pcVar10)();
  }
  uVar1 = local_238 * 0x20 + 0x20;
  if (0xec < uVar1) goto LAB_001086b4;
  memcpy(*(void **)(lVar12 + 0x38),__src,(ulong)uVar1);
  *(undefined4 *)(lVar12 + 0x48) = 4;
  complete(lVar12 + 0x18);
  mutex_unlock(lVar2);
  goto LAB_00107f7c;
LAB_001086b4:
  fortify_panic("memcpy");
  goto LAB_001086c0;
}


/* ==== FUNC mitee_msgq_from_msg_param @ 001086f8 size=224 ==== */

void mitee_msgq_from_msg_param(undefined8 param_1,ulong *param_2,uint param_3,long param_4)

{
  long lVar1;
  long lVar2;
  ulong *puVar3;
  ulong uVar4;
  long local_40;
  long local_38;
  
  lVar2 = g_msgq_dev;
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  *param_2 = (ulong)param_3;
  param_2[2] = *(ulong *)(param_4 + 0x10);
  if (*(long *)(param_4 + 0x18) != -1) {
    lVar1 = lVar2 + 0x1a0;
    local_40 = *(long *)(param_4 + 0x18);
    mutex_lock(lVar1);
    puVar3 = (ulong *)rhashtable_lookup_fast(lVar2 + 0xf8,&local_40);
    if (puVar3 != (ulong *)0x0) {
      uVar4 = *puVar3;
      mutex_unlock(lVar1);
      param_2[3] = uVar4;
      if (uVar4 == 0) {
        uVar4 = 0;
      }
      else {
        uVar4 = (ulong)*(uint6 *)(param_4 + 8);
      }
      goto LAB_0010879c;
    }
    mutex_unlock(lVar1);
  }
  uVar4 = 0;
  param_2[3] = 0;
LAB_0010879c:
  param_2[1] = uVar4;
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC mitee_msgq_to_msg_param @ 001087dc size=92 ==== */

undefined8 mitee_msgq_to_msg_param(undefined8 *param_1,undefined8 *param_2)

{
  long lVar1;
  ulong uVar2;
  undefined8 uVar3;
  
  lVar1 = param_2[3];
  *param_1 = *param_2;
  if (lVar1 == 0) {
    uVar3 = 0xffffffffffffffff;
    param_1[1] = 0;
    param_1[2] = 0;
  }
  else {
    uVar2 = param_2[1];
    *(short *)((long)param_1 + 0xe) = (short)*(undefined4 *)(lVar1 + 0x20);
    *(int *)(param_1 + 1) = (int)uVar2;
    *(short *)((long)param_1 + 0xc) = (short)(uVar2 >> 0x20);
    if (uVar2 >> 0x30 != 0) {
      return 0xffffffea;
    }
    uVar3 = *(undefined8 *)(lVar1 + 0x48);
  }
  param_1[3] = uVar3;
  param_1[2] = param_2[2];
  return 0;
}


/* ==== FUNC mitee_msgq_shm_register @ 0010883c size=1900 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_msgq_shm_register
              (long *param_1,long param_2,undefined8 param_3,ulong param_4,undefined8 param_5)

{
  undefined8 *puVar1;
  uint uVar2;
  uint uVar3;
  void *__s2;
  uint *puVar4;
  undefined4 uVar5;
  ushort uVar6;
  ushort uVar7;
  char cVar8;
  bool bVar9;
  uint uVar10;
  long lVar11;
  long lVar12;
  code *pcVar13;
  int iVar14;
  int iVar15;
  long lVar16;
  undefined4 *puVar17;
  long lVar18;
  long *plVar19;
  ulong *puVar20;
  ulong uVar21;
  ulong uVar22;
  undefined8 extraout_x12;
  undefined8 uVar23;
  long *extraout_x13;
  long *plVar24;
  long extraout_x14;
  uint uVar25;
  long *plVar26;
  uint *puVar27;
  uint *puVar28;
  uint local_80;
  uint local_7c;
  undefined8 local_78;
  uint local_70;
  uint uStack_6c;
  long local_68;
  
  lVar12 = g_msgq_dev;
  lVar16 = sp_el0;
  local_68 = *(long *)(lVar16 + 0x620);
  if (**(long **)(*param_1 + 200) == *param_1) {
    _printk(&DAT_001025ca,"mitee_msgq_shm_register");
    iVar14 = -0xd;
    goto LAB_00108b8c;
  }
  iVar14 = optee_check_mem_type(param_5,param_4);
  if (iVar14 != 0) goto LAB_00108b8c;
  lVar16 = kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0x10);
  if (lVar16 == 0) {
    _printk(&DAT_00103889,"mitee_msgq_shm_register");
    iVar14 = -0xc;
    goto LAB_00108b8c;
  }
  iVar14 = sg_alloc_table_from_pages_segment
                     (lVar16,param_3,param_4 & 0xffffffff,0,param_4 << 0xc,0xffffffff,0xcc0);
  if (iVar14 == 0) {
    local_80 = 0;
    puVar17 = (undefined4 *)kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0xc);
    if (puVar17 == (undefined4 *)0x0) {
LAB_00108b30:
      uVar25 = 0;
      iVar14 = -0xc;
    }
    else {
      uVar5 = *(undefined4 *)(lVar16 + 0xc);
      *puVar17 = 2;
      uVar6 = *(ushort *)(lVar12 + 0xa8);
      *(undefined1 *)((long)puVar17 + 6) = 6;
      local_7c = (uint)uVar6;
      *(ushort *)(puVar17 + 1) = uVar6;
      uVar7 = *(ushort *)(lVar12 + 0xaa);
      *(undefined1 *)((long)puVar17 + 10) = 6;
      uStack_6c = (uint)uVar7;
      *(ushort *)(puVar17 + 2) = uVar7;
      local_70 = (uint)uVar6;
      local_78 = 0x600000006;
      iVar14 = hyp_assign_table(lVar16,&local_7c,1,&local_70,&local_78,2);
      if (iVar14 != 0) {
        _printk(&DAT_001020bc,"assign_sgt_perm",iVar14);
      }
      lVar18 = sgt_to_gh_sgl_desc(lVar16,uVar5);
      if (lVar18 == 0) {
        kfree(puVar17);
        goto LAB_00108b30;
      }
      iVar14 = ghd_rm_mem_share(0,0,0,puVar17,lVar18,0,&local_80);
      if (iVar14 != 0) {
        _printk(&DAT_00101c5b,iVar14);
        local_80 = 0;
      }
      uVar25 = local_80;
      kfree(lVar18);
      kfree(puVar17);
      if (iVar14 == 0) {
        plVar19 = (long *)kmalloc_trace(___mutex_init,0xcc0,0x20);
        if (plVar19 == (long *)0x0) {
          iVar14 = -0xc;
        }
        else {
          plVar19[1] = lVar16;
          plVar19[2] = (ulong)uVar25;
          *plVar19 = param_2;
          mutex_lock(lVar12 + 0x1a0);
          if (*(long *)(lVar12 + 0x120) != 0) {
                    /* WARNING: Does not return */
            pcVar13 = (code *)SoftwareBreakpoint(0x800,0x108c70);
            (*pcVar13)();
          }
          uVar6 = *(ushort *)(lVar12 + 0x10e);
          uVar7 = *(ushort *)(lVar12 + 0x10c);
          puVar1 = (undefined8 *)(lVar12 + 0xf8);
          __rcu_read_lock();
          puVar28 = (uint *)*puVar1;
          uVar21 = (ulong)*(ushort *)(lVar12 + 0x10e);
          if ((((uVar21 - 0x2d < 0xffffffffffffffdf) || ((uVar21 & 0xfffc) == 0xc)) ||
              (uVar21 - 0x29 < 0xffffffffffffffdf)) || ((uVar21 & 0xfffc) == 8)) {
                    /* WARNING: Does not return */
            pcVar13 = (code *)SoftwareBreakpoint(1,0x108c6c);
            (*pcVar13)();
          }
          plVar24 = plVar19 + 3;
          uVar2 = puVar28[2] + 0xdeadbef7;
          uVar3 = *(int *)((long)plVar24 + (0x14 - uVar21)) + uVar2;
          uVar10 = (uVar3 ^ uVar2) - (uVar3 >> 0x12 | uVar3 * 0x4000);
          uVar2 = (uVar10 ^ *(int *)((long)plVar24 + (0x10 - uVar21)) + uVar2) -
                  (uVar10 >> 0x15 | uVar10 * 0x800);
          uVar3 = (uVar2 ^ uVar3) - (uVar2 >> 7 | uVar2 * 0x2000000);
          uVar10 = (uVar3 ^ uVar10) - (uVar3 >> 0x10 | uVar3 * 0x10000);
          uVar2 = (uVar10 ^ uVar2) - (uVar10 >> 0x1c | uVar10 * 0x10);
          uVar2 = (uVar2 ^ uVar3) - (uVar2 >> 0x12 | uVar2 * 0x4000);
          if (puVar28[1] == 0) {
            puVar20 = (ulong *)(puVar28 +
                               (ulong)((uVar2 ^ uVar10) - (uVar2 >> 8 | uVar2 * 0x1000000) &
                                      *puVar28 - 1) * 2 + 0x10);
            if (puVar20 == (ulong *)0x0) goto LAB_00108c5c;
LAB_00108acc:
            uVar23 = daif;
            lVar18 = sp_el0;
            uVar21 = daif;
            daif = uVar21 | 0xc0;
            uVar21 = ((ulong)uVar7 - (ulong)uVar6) + 0x18;
            *(int *)(lVar18 + 0x10) = *(int *)(lVar18 + 0x10) + 1;
            __s2 = (void *)((long)plVar24 + ((ulong)uVar7 - (ulong)uVar6));
            if ((*puVar20 & 1) == 0) goto LAB_00108c70;
            do {
              do {
                lVar11 = *(long *)(lVar18 + 0x10) + -1;
                *(int *)(lVar18 + 0x10) = (int)lVar11;
                if ((lVar11 == 0) || (*(long *)(lVar18 + 0x10) == 0)) {
                  preempt_schedule();
                }
                do {
                  Yield();
                } while ((*puVar20 & 1) != 0);
                *(int *)(lVar18 + 0x10) = *(int *)(lVar18 + 0x10) + 1;
              } while ((*puVar20 & 1) != 0);
LAB_00108c70:
              Hint_Prefetch(puVar20,2,0,1);
              do {
                uVar22 = *puVar20;
                cVar8 = '\x01';
                bVar9 = (bool)ExclusiveMonitorPass(puVar20,0x10);
                if (bVar9) {
                  *puVar20 = uVar22 | 1;
                  cVar8 = ExclusiveMonitorsStatus();
                }
              } while (cVar8 != '\0');
            } while ((uVar22 & 1) != 0);
            if (*(long *)(puVar28 + 0xc) == 0) {
              puVar27 = (uint *)((ulong)puVar20 | 1);
              if ((uint *)(*puVar20 & 0xfffffffffffffffe) != (uint *)0x0) {
                puVar27 = (uint *)(*puVar20 & 0xfffffffffffffffe);
              }
              if (((ulong)puVar27 & 1) == 0) {
                plVar26 = (long *)0x10;
                uVar22 = 0;
                if (uVar21 < 0x21) {
                  uVar22 = 0x20 - uVar21;
                }
                do {
                  if (__s2 != (void *)0x0) {
                    if (uVar22 < *(ushort *)(lVar12 + 0x10a)) {
                      fortify_panic("memcmp");
                      uVar23 = extraout_x12;
                      plVar24 = extraout_x13;
                      lVar18 = extraout_x14;
                      goto LAB_00108f78;
                    }
                    iVar14 = bcmp((void *)((long)puVar27 +
                                          ((ulong)*(ushort *)(lVar12 + 0x10c) -
                                          (ulong)*(ushort *)(lVar12 + 0x10e))),__s2,
                                  (ulong)*(ushort *)(lVar12 + 0x10a));
                    if (iVar14 == 0) {
                      uVar21 = (long)puVar27 - (ulong)*(ushort *)(lVar12 + 0x10e);
                      goto LAB_00108d78;
                    }
                  }
                  puVar27 = *(uint **)puVar27;
                  uVar2 = (int)plVar26 - 1;
                  plVar26 = (long *)(ulong)uVar2;
                } while (((ulong)puVar27 & 1) == 0);
                if ((int)uVar2 < 1) goto LAB_00108eb8;
              }
              puVar27 = (uint *)(lVar12 + 0x19c);
              if (*puVar27 < *(uint *)(lVar12 + 0x104)) {
                if ((*puVar28 < *puVar27) && (*puVar28 <= *(int *)(lVar12 + 0x110) - 1U))
                goto LAB_00108eb8;
                puVar4 = (uint *)((ulong)puVar20 | 1);
                if ((uint *)(*puVar20 & 0xfffffffffffffffe) != (uint *)0x0) {
                  puVar4 = (uint *)(*puVar20 & 0xfffffffffffffffe);
                }
                *plVar24 = (long)puVar4;
                plVar26 = plVar19;
LAB_00108f78:
                Hint_Prefetch(puVar27,2,0,1);
                do {
                  cVar8 = '\x01';
                  bVar9 = (bool)ExclusiveMonitorPass(puVar27,0x10);
                  if (bVar9) {
                    *puVar27 = *puVar27 + 1;
                    cVar8 = ExclusiveMonitorsStatus();
                  }
                } while (cVar8 != '\0');
                *puVar20 = (ulong)plVar24;
                lVar11 = *(long *)(lVar18 + 0x10) + -1;
                *(int *)(lVar18 + 0x10) = (int)lVar11;
                if ((lVar11 == 0) || (*(long *)(lVar18 + 0x10) == 0)) {
                  preempt_schedule();
                }
                daif = uVar23;
                if (((*puVar28 >> 2) * 3 < *puVar27) && (*puVar28 <= *(int *)(lVar12 + 0x110) - 1U))
                {
                  queue_work_on(0x20,_system_wq,lVar12 + 0x138);
                }
                uVar21 = 0;
                plVar19 = plVar26;
              }
              else {
                uVar21 = 0xfffffffffffffff9;
LAB_00108d78:
                Hint_Prefetch(puVar20,2,0,1);
                do {
                  cVar8 = '\x01';
                  bVar9 = (bool)ExclusiveMonitorPass(puVar20,0x10);
                  if (bVar9) {
                    *puVar20 = *puVar20 & 0xfffffffffffffffe;
                    cVar8 = ExclusiveMonitorsStatus();
                  }
                } while (cVar8 != '\0');
                lVar11 = *(long *)(lVar18 + 0x10) + -1;
                *(int *)(lVar18 + 0x10) = (int)lVar11;
                if ((lVar11 == 0) || (*(long *)(lVar18 + 0x10) == 0)) {
                  preempt_schedule();
                }
                daif = uVar23;
              }
              goto LAB_00108e88;
            }
LAB_00108eb8:
            Hint_Prefetch(puVar20,2,0,1);
            do {
              cVar8 = '\x01';
              bVar9 = (bool)ExclusiveMonitorPass(puVar20,0x10);
              if (bVar9) {
                *puVar20 = *puVar20 & 0xfffffffffffffffe;
                cVar8 = ExclusiveMonitorsStatus();
              }
            } while (cVar8 != '\0');
            lVar11 = *(long *)(lVar18 + 0x10) + -1;
            *(int *)(lVar18 + 0x10) = (int)lVar11;
            if ((lVar11 == 0) || (*(long *)(lVar18 + 0x10) == 0)) {
              preempt_schedule();
            }
            daif = uVar23;
            __rcu_read_unlock();
            uVar21 = rhashtable_insert_slow(puVar1,__s2,plVar24);
          }
          else {
            puVar20 = (ulong *)rht_bucket_nested_insert(puVar1,puVar28);
            if (puVar20 != (ulong *)0x0) goto LAB_00108acc;
LAB_00108c5c:
            uVar21 = 0xfffffffffffffff4;
LAB_00108e88:
            __rcu_read_unlock();
          }
          iVar15 = 0;
          if (uVar21 != 0) {
            iVar15 = -0x11;
          }
          iVar14 = (int)uVar21;
          if (uVar21 < 0xfffffffffffff001) {
            iVar14 = iVar15;
          }
          mutex_unlock(lVar12 + 0x1a0);
          if (iVar14 == 0) {
            *(ulong *)(param_2 + 0x48) = (ulong)uVar25;
            goto LAB_00108b8c;
          }
          kfree(plVar19);
        }
        _printk(&DAT_001015c7,"mitee_msgq_shm_register",iVar14);
      }
    }
    ghd_rm_mem_reclaim(uVar25,0);
    local_70 = (uint)*(ushort *)(lVar12 + 0xa8);
    local_78 = CONCAT44(local_78._4_4_,local_70);
    uStack_6c = (uint)*(ushort *)(lVar12 + 0xaa);
    local_7c = 7;
    iVar15 = hyp_assign_table(lVar16,&local_70,2,&local_78,&local_7c,1);
    if (iVar15 != 0) {
      _printk(&DAT_001020bc,"assign_sgt_perm",iVar15);
    }
    sg_free_table(lVar16);
  }
  kfree(lVar16);
LAB_00108b8c:
  lVar16 = sp_el0;
  if (*(long *)(lVar16 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar14;
}


/* ==== FUNC mitee_msgq_shm_unregister @ 00109010 size=484 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_msgq_shm_unregister(long *param_1,long param_2)

{
  long lVar1;
  int iVar2;
  int iVar3;
  undefined4 *puVar4;
  long lVar5;
  code *pcVar6;
  undefined8 uVar7;
  ulong uVar8;
  long lVar9;
  undefined4 local_68;
  uint local_64;
  ulong local_60;
  long local_58;
  
  lVar1 = g_msgq_dev;
  lVar9 = sp_el0;
  local_58 = *(long *)(lVar9 + 0x620);
  uVar8 = *(ulong *)(param_2 + 0x48);
  lVar9 = *(long *)(*param_1 + 200);
  puVar4 = (undefined4 *)kmalloc_trace(_destroy_workqueue,0xdc0,0x40);
  if (puVar4 == (undefined4 *)0x0) {
    iVar2 = -0xc;
  }
  else {
    puVar4[7] = 1;
    *puVar4 = 5;
    *(undefined8 *)(puVar4 + 8) = 5;
    *(ulong *)(puVar4 + 0xe) = uVar8;
    local_60 = uVar8;
    mutex_lock(lVar1 + 0x1a0);
    lVar5 = rhashtable_lookup_fast(lVar1 + 0xf8,&local_60);
    if (lVar5 == 0) {
      uVar7 = 0;
    }
    else {
      uVar7 = *(undefined8 *)(lVar5 + 8);
    }
    mutex_unlock(lVar1 + 0x1a0);
    mitee_shm_rem_mem_handle(lVar1,uVar8);
    *(undefined8 *)(param_2 + 0x48) = 0;
    pcVar6 = (code *)**(undefined8 **)(lVar9 + 0x10);
    if (*(int *)(pcVar6 + -4) != -0x15cd4e2) {
                    /* WARNING: Does not return */
      pcVar6 = (code *)SoftwareBreakpoint(0x8228,0x109100);
      (*pcVar6)();
    }
    iVar2 = (*pcVar6)(param_1,puVar4);
    if (iVar2 != 0) {
      _printk(&DAT_001034fc,uVar8,iVar2);
    }
    iVar2 = ghd_rm_mem_reclaim(uVar8 & 0xffffffff,0);
    if (iVar2 != 0) {
      _printk(&DAT_00103750,uVar8,iVar2);
    }
    local_64 = (uint)*(ushort *)(lVar1 + 0xa8);
    local_60 = (ulong)CONCAT24(*(undefined2 *)(lVar1 + 0xaa),local_64);
    local_68 = 7;
    iVar3 = hyp_assign_table(uVar7,&local_60,2,&local_64,&local_68,1);
    if (iVar3 != 0) {
      _printk(&DAT_001020bc,"assign_sgt_perm",iVar3);
    }
    sg_free_table(uVar7);
    kfree(uVar7);
    kfree(puVar4);
  }
  lVar9 = sp_el0;
  if (*(long *)(lVar9 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar2;
}


/* ==== FUNC mitee_shm_rem_mem_handle @ 001091f4 size=912 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void mitee_shm_rem_mem_handle(long param_1,undefined8 param_2)

{
  long lVar1;
  ulong *puVar2;
  uint *puVar3;
  uint uVar4;
  uint uVar5;
  char cVar6;
  bool bVar7;
  uint uVar8;
  long lVar9;
  long lVar10;
  undefined8 uVar11;
  long lVar12;
  ulong *puVar13;
  ulong uVar14;
  ulong *puVar15;
  ulong *puVar16;
  uint *puVar17;
  undefined8 local_70;
  long local_68;
  
  lVar12 = sp_el0;
  lVar1 = param_1 + 0x1a0;
  local_68 = *(long *)(lVar12 + 0x620);
  local_70 = param_2;
  mutex_lock(lVar1);
  lVar12 = rhashtable_lookup_fast((undefined8 *)(param_1 + 0xf8),&local_70);
  if (lVar12 != 0) {
    puVar2 = (ulong *)(lVar12 + 0x18);
    __rcu_read_lock();
    puVar17 = *(uint **)(param_1 + 0xf8);
    lVar10 = sp_el0;
LAB_00109284:
    uVar4 = puVar17[2] + 0xdeadbef7;
    uVar5 = *(int *)((long)puVar2 + (0x14 - (ulong)*(ushort *)(param_1 + 0x10e))) + uVar4;
    uVar8 = (uVar5 ^ uVar4) - (uVar5 >> 0x12 | uVar5 * 0x4000);
    uVar4 = (uVar8 ^ *(int *)((long)puVar2 + (0x10 - (ulong)*(ushort *)(param_1 + 0x10e))) + uVar4)
            - (uVar8 >> 0x15 | uVar8 * 0x800);
    uVar5 = (uVar4 ^ uVar5) - (uVar4 >> 7 | uVar4 * 0x2000000);
    uVar8 = (uVar5 ^ uVar8) - (uVar5 >> 0x10 | uVar5 * 0x10000);
    uVar4 = (uVar8 ^ uVar4) - (uVar8 >> 0x1c | uVar8 * 0x10);
    uVar4 = (uVar4 ^ uVar5) - (uVar4 >> 0x12 | uVar4 * 0x4000);
    if (puVar17[1] == 0) {
      puVar13 = (ulong *)(puVar17 +
                         (ulong)((uVar4 ^ uVar8) - (uVar4 >> 8 | uVar4 * 0x1000000) & *puVar17 - 1)
                         * 2 + 0x10);
    }
    else {
      puVar13 = (ulong *)__rht_bucket_nested(puVar17);
    }
    if (puVar13 != (ulong *)0x0) {
      uVar11 = daif;
      uVar14 = daif;
      daif = uVar14 | 0xc0;
      *(int *)(lVar10 + 0x10) = *(int *)(lVar10 + 0x10) + 1;
      uVar14 = *puVar13;
      do {
        if ((uVar14 & 1) == 0) {
          Hint_Prefetch(puVar13,2,0,1);
          do {
            uVar14 = *puVar13;
            cVar6 = '\x01';
            bVar7 = (bool)ExclusiveMonitorPass(puVar13,0x10);
            if (bVar7) {
              *puVar13 = uVar14 | 1;
              cVar6 = ExclusiveMonitorsStatus();
            }
          } while (cVar6 != '\0');
          if ((uVar14 & 1) == 0) goto LAB_001093ac;
        }
        lVar9 = *(long *)(lVar10 + 0x10) + -1;
        *(int *)(lVar10 + 0x10) = (int)lVar9;
        if ((lVar9 == 0) || (*(long *)(lVar10 + 0x10) == 0)) {
          preempt_schedule();
        }
        do {
          Yield();
        } while ((*puVar13 & 1) != 0);
        *(int *)(lVar10 + 0x10) = *(int *)(lVar10 + 0x10) + 1;
        uVar14 = *puVar13;
      } while( true );
    }
    goto LAB_00109278;
  }
LAB_00109470:
  mutex_unlock(lVar1);
LAB_00109508:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
LAB_001093ac:
  puVar16 = (ulong *)((ulong)puVar13 | 1);
  if ((ulong *)(*puVar13 & 0xfffffffffffffffe) != (ulong *)0x0) {
    puVar16 = (ulong *)(*puVar13 & 0xfffffffffffffffe);
  }
  if (((ulong)puVar16 & 1) != 0) {
LAB_00109418:
    Hint_Prefetch(puVar13,2,0,1);
    do {
      cVar6 = '\x01';
      bVar7 = (bool)ExclusiveMonitorPass(puVar13,0x10);
      if (bVar7) {
        *puVar13 = *puVar13 & 0xfffffffffffffffe;
        cVar6 = ExclusiveMonitorsStatus();
      }
    } while (cVar6 != '\0');
    lVar9 = *(long *)(lVar10 + 0x10) + -1;
    *(int *)(lVar10 + 0x10) = (int)lVar9;
    if ((lVar9 == 0) || (*(long *)(lVar10 + 0x10) == 0)) {
      preempt_schedule();
    }
    daif = uVar11;
LAB_00109278:
    puVar17 = *(uint **)(puVar17 + 0xc);
    if (puVar17 == (uint *)0x0) goto LAB_0010946c;
    goto LAB_00109284;
  }
  if (puVar2 != puVar16) {
    while (puVar15 = puVar16, puVar16 = (ulong *)*puVar15, ((ulong)puVar16 & 1) == 0) {
      if (puVar16 == puVar2) {
        uVar14 = *puVar2;
        if (puVar15 != (ulong *)0x0) {
          *puVar15 = uVar14;
          Hint_Prefetch(puVar13,2,0,1);
          do {
            cVar6 = '\x01';
            bVar7 = (bool)ExclusiveMonitorPass(puVar13,0x10);
            if (bVar7) {
              *puVar13 = *puVar13 & 0xfffffffffffffffe;
              cVar6 = ExclusiveMonitorsStatus();
            }
          } while (cVar6 != '\0');
          lVar9 = *(long *)(lVar10 + 0x10) + -1;
          *(int *)(lVar10 + 0x10) = (int)lVar9;
          if ((lVar9 == 0) || (*(long *)(lVar10 + 0x10) == 0)) {
            preempt_schedule();
          }
          daif = uVar11;
          goto LAB_001094ac;
        }
        goto LAB_00109480;
      }
    }
    goto LAB_00109418;
  }
  uVar14 = *puVar2;
LAB_00109480:
  if ((uVar14 & 1) != 0) {
    uVar14 = 0;
  }
  *puVar13 = uVar14;
  lVar9 = *(long *)(lVar10 + 0x10) + -1;
  *(int *)(lVar10 + 0x10) = (int)lVar9;
  if ((lVar9 == 0) || (*(long *)(lVar10 + 0x10) == 0)) {
    preempt_schedule();
  }
  daif = uVar11;
LAB_001094ac:
  puVar3 = (uint *)(param_1 + 0x19c);
  Hint_Prefetch(puVar3,2,0,1);
  do {
    cVar6 = '\x01';
    bVar7 = (bool)ExclusiveMonitorPass(puVar3,0x10);
    if (bVar7) {
      *puVar3 = *puVar3 - 1;
      cVar6 = ExclusiveMonitorsStatus();
    }
  } while (cVar6 != '\0');
  if (((*(char *)(param_1 + 0x116) != '\0') && (*puVar3 < (*puVar17 * 3) / 10)) &&
     ((uint)*(ushort *)(param_1 + 0x114) < *puVar17)) {
    queue_work_on(0x20,_system_wq,param_1 + 0x138);
  }
  __rcu_read_unlock();
  mutex_unlock(lVar1);
  kfree(lVar12);
  goto LAB_00109508;
LAB_0010946c:
  __rcu_read_unlock();
  goto LAB_00109470;
}


/* ==== FUNC mitee_msgq_shm_unregister_supp @ 001095ec size=308 ==== */

int mitee_msgq_shm_unregister_supp(undefined8 param_1,long param_2)

{
  long lVar1;
  long lVar2;
  int iVar3;
  int iVar4;
  long lVar5;
  undefined8 uVar6;
  ulong uVar7;
  undefined4 local_48;
  uint local_44;
  ulong local_40;
  long local_38;
  
  lVar2 = g_msgq_dev;
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  uVar7 = *(ulong *)(param_2 + 0x48);
  lVar1 = g_msgq_dev + 0x1a0;
  local_40 = uVar7;
  mutex_lock(lVar1);
  lVar5 = rhashtable_lookup_fast(lVar2 + 0xf8,&local_40);
  if (lVar5 == 0) {
    uVar6 = 0;
  }
  else {
    uVar6 = *(undefined8 *)(lVar5 + 8);
  }
  mutex_unlock(lVar1);
  mitee_shm_rem_mem_handle(lVar2,uVar7);
  iVar3 = ghd_rm_mem_reclaim(uVar7 & 0xffffffff,0);
  if (iVar3 != 0) {
    _printk(&DAT_00103750,uVar7,iVar3);
  }
  local_44 = (uint)*(ushort *)(lVar2 + 0xa8);
  local_40 = (ulong)CONCAT24(*(undefined2 *)(lVar2 + 0xaa),local_44);
  local_48 = 7;
  iVar4 = hyp_assign_table(uVar6,&local_40,2,&local_44,&local_48,1);
  if (iVar4 != 0) {
    _printk(&DAT_001020bc,"assign_sgt_perm",iVar4);
  }
  sg_free_table(uVar6);
  kfree(uVar6);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar3;
}


/* ==== FUNC mitee_msgq_secmem_lend @ 00109724 size=636 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_msgq_secmem_lend(ulong *param_1,long param_2,undefined4 param_3)

{
  long *plVar1;
  long *plVar2;
  undefined4 uVar3;
  ushort uVar4;
  long lVar5;
  uint uVar6;
  int iVar7;
  int iVar8;
  undefined4 *puVar9;
  long lVar10;
  long *plVar11;
  long *plVar12;
  uint local_68;
  uint local_64;
  uint uStack_60;
  uint local_5c;
  long local_58;
  
  lVar5 = g_msgq_dev;
  lVar10 = sp_el0;
  local_58 = *(long *)(lVar10 + 0x620);
  local_68 = 0;
  puVar9 = (undefined4 *)kmalloc_trace(___tracepoint_mmap_lock_acquire_returned,0xdc0,8);
  if (puVar9 == (undefined4 *)0x0) {
    iVar7 = -0xc;
  }
  else {
    uVar3 = *(undefined4 *)(param_2 + 0xc);
    *puVar9 = 1;
    uVar4 = *(ushort *)(lVar5 + 0xaa);
    *(undefined1 *)((long)puVar9 + 6) = 7;
    uStack_60 = (uint)uVar4;
    *(ushort *)(puVar9 + 1) = uVar4;
    local_64 = 7;
    local_5c = (uint)*(ushort *)(lVar5 + 0xa8);
    iVar7 = hyp_assign_table(param_2,&local_5c,1,&uStack_60,&local_64,1);
    if (iVar7 == 0) {
      lVar10 = sgt_to_gh_sgl_desc(param_2,uVar3);
      if (lVar10 != 0) {
        iVar7 = ghd_rm_mem_lend(0,0,0,puVar9,lVar10,0,&local_68);
        if (iVar7 != 0) {
          _printk(&DAT_001020f6,iVar7);
          local_68 = 0;
        }
        uVar6 = local_68;
        kfree(lVar10);
        kfree(puVar9);
        if ((iVar7 == 0) &&
           (plVar11 = (long *)kmalloc_trace(_destroy_workqueue,0xcc0,0x28), plVar11 != (long *)0x0))
        {
          *(undefined4 *)(plVar11 + 2) = param_3;
          *plVar11 = param_2;
          plVar11[1] = (ulong)uVar6;
          mutex_lock(lVar5 + 0x1e0);
          plVar1 = plVar11 + 3;
          plVar2 = (long *)(lVar5 + 0x1d0);
          plVar12 = *(long **)(lVar5 + 0x1d8);
          if ((plVar1 == plVar2) || ((plVar12 == plVar1 || ((long *)*plVar12 != plVar2)))) {
            __list_add_valid_or_report();
          }
          else {
            *(long **)(lVar5 + 0x1d8) = plVar1;
            plVar11[3] = (long)plVar2;
            plVar11[4] = (long)plVar12;
            *plVar12 = (long)plVar1;
          }
          mutex_unlock(lVar5 + 0x1e0);
          iVar7 = 0;
          *param_1 = (ulong)uVar6;
          goto LAB_00109888;
        }
        if (uVar6 != 0) {
          ghd_rm_mem_reclaim(uVar6,0);
        }
        goto LAB_00109848;
      }
      iVar7 = -0xc;
    }
    else {
      _printk(&DAT_001020bc,"assign_sgt_perm_lend",iVar7);
    }
    kfree(puVar9);
  }
LAB_00109848:
  local_64 = (uint)*(ushort *)(lVar5 + 0xaa);
  uStack_60 = 7;
  local_5c = (uint)*(ushort *)(lVar5 + 0xa8);
  iVar8 = hyp_assign_table(param_2,&local_64,1,&local_5c,&uStack_60,1);
  if (iVar8 != 0) {
    _printk(&DAT_001020bc,"assign_sgt_perm_lend",iVar8);
  }
  mitee_free_memory_sgt(param_3,param_2);
LAB_00109888:
  lVar10 = sp_el0;
  if (*(long *)(lVar10 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar7;
}


/* ==== FUNC mitee_msgq_driver_init @ 001099a4 size=44 ==== */

void mitee_msgq_driver_init(void)

{
  __platform_driver_register(&mitee_msgq_driver,&__this_module);
  return;
}


/* ==== FUNC mitee_msgq_driver_deinit @ 001099d4 size=36 ==== */

void mitee_msgq_driver_deinit(void)

{
  platform_driver_unregister(&mitee_msgq_driver);
  return;
}


/* ==== FUNC mitee_msgq_get_vm_state.llvm.2431501867487422628 @ 001099fc size=16 ==== */

undefined4 mitee_msgq_get_vm_state_llvm_2431501867487422628(void)

{
  return *(undefined4 *)(g_msgq_dev + 0xf0);
}


/* ==== FUNC mitee_msgq_round_trip_call.llvm.2431501867487422628 @ 00109a10 size=768 ==== */

undefined8 mitee_msgq_round_trip_call_llvm_2431501867487422628(long *param_1)

{
  uint *puVar1;
  long lVar2;
  char *pcVar3;
  long lVar4;
  uint uVar5;
  uint uVar6;
  code *pcVar7;
  undefined *puVar8;
  uint uVar9;
  long lVar10;
  undefined8 uVar11;
  uint *puVar12;
  char *pcVar13;
  long lVar14;
  long lVar15;
  long lVar16;
  long lVar17;
  undefined8 local_b8;
  undefined8 uStack_b0;
  undefined8 local_a8;
  undefined8 uStack_a0;
  undefined8 local_98;
  long lStack_90;
  long local_88;
  long lStack_80;
  long local_78;
  long lStack_70;
  long local_68;
  
  lVar16 = g_msgq_dev;
  lVar10 = sp_el0;
  local_68 = *(long *)(lVar10 + 0x620);
  if (g_msgq_dev == 0) {
    puVar8 = &DAT_001017c7;
LAB_00109cc8:
    _printk(puVar8);
    uVar11 = 0xffffffff;
  }
  else {
    lVar10 = *param_1;
    if ((int)lVar10 < 0) {
      if (*(uint *)(g_msgq_dev + 0xf0) < 2) {
LAB_00109cc0:
        puVar8 = &DAT_001011c3;
        goto LAB_00109cc8;
      }
      uStack_a0 = 0;
      local_a8 = 0x8000;
      local_b8 = 0x5147534d4f414958;
      uStack_b0 = 0x2800000003;
      local_88 = param_1[1];
      lStack_80 = param_1[2];
      local_98 = 0;
      local_78 = param_1[3];
      lStack_70 = param_1[4];
      lStack_90 = lVar10;
      gh_msgq_send(*(undefined8 *)(g_msgq_dev + 0xb0),&local_b8,0x50,0);
      puVar12 = *(uint **)(lVar16 + 0xc0);
      puVar1 = puVar12 + 0x144;
      _raw_spin_lock(puVar1);
      uVar9 = puVar12[1];
      if (*puVar12 == uVar9) {
        do {
          _raw_spin_unlock(puVar1);
          wait_for_completion(puVar12 + 0x146);
          _raw_spin_lock(puVar1);
          uVar9 = puVar12[1];
        } while (*puVar12 == uVar9);
      }
      if (0x20 < uVar9) {
                    /* WARNING: Does not return */
        pcVar7 = (code *)SoftwareBreakpoint(0x5512,0x109d10);
        (*pcVar7)();
      }
      uVar5 = puVar12[2];
      uVar6 = 0;
      if (uVar5 != 0) {
        uVar6 = (uVar9 + 1) / uVar5;
      }
      lVar10 = *(long *)(puVar12 + (ulong)uVar9 * 10 + 4);
      lVar14 = *(long *)(puVar12 + (ulong)uVar9 * 10 + 6);
      lVar17 = *(long *)(puVar12 + (ulong)uVar9 * 10 + 0xc);
      lVar16 = *(long *)(puVar12 + (ulong)uVar9 * 10 + 8);
      lVar15 = *(long *)(puVar12 + (ulong)uVar9 * 10 + 10);
      (puVar12 + (ulong)uVar9 * 10 + 4)[0] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 4)[1] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 6)[0] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 6)[1] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 8)[0] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 8)[1] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 10)[0] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 10)[1] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 0xc)[0] = 0;
      (puVar12 + (ulong)uVar9 * 10 + 0xc)[1] = 0;
      puVar12[1] = (uVar9 + 1) - uVar6 * uVar5;
      _raw_spin_unlock(puVar1);
    }
    else {
      if (lVar10 == 0xc) {
        uVar11 = 0;
        *(long *)(g_msgq_dev + 0xd0) = param_1[1];
        lVar10 = param_1[2];
        *(undefined4 *)(lVar16 + 0xec) = 0;
        *(long *)(lVar16 + 0xd8) = lVar10;
        goto LAB_00109b80;
      }
      if (lVar10 == 0xb) {
        uVar11 = 0;
        *param_1 = *(long *)(g_msgq_dev + 0x68) + 0x200000;
        param_1[1] = *(long *)(lVar16 + 0x70) + -0x200000;
        goto LAB_00109b80;
      }
      if (lVar10 == 10) {
        uVar11 = 0;
        *param_1 = *(long *)(g_msgq_dev + 0x68);
        param_1[1] = 0x200000;
        param_1[2] = 1;
        goto LAB_00109b80;
      }
      if (*(uint *)(g_msgq_dev + 0xf0) < 2) goto LAB_00109cc0;
      lVar14 = param_1[3];
      lVar17 = param_1[4];
      lVar15 = param_1[1];
      lVar4 = param_1[2];
      lVar2 = *(long *)(g_msgq_dev + 200) + 0x30;
      mutex_lock(lVar2);
      uStack_a0 = 0;
      local_a8 = 0x8000;
      local_b8 = 0x5147534d4f414958;
      uStack_b0 = 0x2800000002;
      local_98 = 0;
      lStack_90 = lVar10;
      local_88 = lVar15;
      lStack_80 = lVar4;
      local_78 = lVar14;
      lStack_70 = lVar17;
      gh_msgq_send(*(undefined8 *)(lVar16 + 0xb0),&local_b8,0x50,0);
      pcVar13 = *(char **)(lVar16 + 200);
      wait_for_completion(pcVar13 + 0x68);
      pcVar3 = pcVar13 + 0x60;
      _raw_spin_lock(pcVar3);
      if (*pcVar13 == '\0') {
        _raw_spin_unlock(pcVar3);
        _printk(&DAT_00103361);
        uVar11 = 0xffffffff;
        _printk(&DAT_00103683,0xffffffff);
        mutex_unlock(lVar2);
        goto LAB_00109b80;
      }
      lVar10 = *(long *)(pcVar13 + 8);
      lVar14 = *(long *)(pcVar13 + 0x10);
      lVar16 = *(long *)(pcVar13 + 0x18);
      lVar15 = *(long *)(pcVar13 + 0x20);
      lVar17 = *(long *)(pcVar13 + 0x28);
      pcVar13[8] = '\0';
      pcVar13[9] = '\0';
      pcVar13[10] = '\0';
      pcVar13[0xb] = '\0';
      pcVar13[0xc] = '\0';
      pcVar13[0xd] = '\0';
      pcVar13[0xe] = '\0';
      pcVar13[0xf] = '\0';
      pcVar13[0x10] = '\0';
      pcVar13[0x11] = '\0';
      pcVar13[0x12] = '\0';
      pcVar13[0x13] = '\0';
      pcVar13[0x14] = '\0';
      pcVar13[0x15] = '\0';
      pcVar13[0x16] = '\0';
      pcVar13[0x17] = '\0';
      pcVar13[0x18] = '\0';
      pcVar13[0x19] = '\0';
      pcVar13[0x1a] = '\0';
      pcVar13[0x1b] = '\0';
      pcVar13[0x1c] = '\0';
      pcVar13[0x1d] = '\0';
      pcVar13[0x1e] = '\0';
      pcVar13[0x1f] = '\0';
      pcVar13[0x20] = '\0';
      pcVar13[0x21] = '\0';
      pcVar13[0x22] = '\0';
      pcVar13[0x23] = '\0';
      pcVar13[0x24] = '\0';
      pcVar13[0x25] = '\0';
      pcVar13[0x26] = '\0';
      pcVar13[0x27] = '\0';
      pcVar13[0x28] = '\0';
      pcVar13[0x29] = '\0';
      pcVar13[0x2a] = '\0';
      pcVar13[0x2b] = '\0';
      pcVar13[0x2c] = '\0';
      pcVar13[0x2d] = '\0';
      pcVar13[0x2e] = '\0';
      pcVar13[0x2f] = '\0';
      *pcVar13 = '\0';
      _raw_spin_unlock(pcVar3);
      mutex_unlock(lVar2);
    }
    uVar11 = 0;
    *param_1 = lVar10;
    param_1[1] = lVar14;
    param_1[2] = lVar16;
    param_1[3] = lVar15;
    param_1[4] = lVar17;
  }
LAB_00109b80:
  lVar10 = sp_el0;
  if (*(long *)(lVar10 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar11;
}


/* ==== FUNC rhashtable_lookup_fast @ 00109d10 size=348 ==== */

long rhashtable_lookup_fast(undefined8 *param_1,int *param_2)

{
  uint uVar1;
  uint uVar2;
  uint uVar3;
  ulong *puVar4;
  int iVar5;
  ulong *puVar6;
  long lVar7;
  int *piVar8;
  
  __rcu_read_lock();
  piVar8 = (int *)*param_1;
  do {
    uVar1 = piVar8[2] + 0xdeadbef7;
    uVar2 = param_2[1] + uVar1;
    uVar3 = (uVar2 ^ uVar1) - (uVar2 >> 0x12 | uVar2 * 0x4000);
    uVar1 = (uVar3 ^ *param_2 + uVar1) - (uVar3 >> 0x15 | uVar3 * 0x800);
    uVar2 = (uVar1 ^ uVar2) - (uVar1 >> 7 | uVar1 * 0x2000000);
    uVar3 = (uVar2 ^ uVar3) - (uVar2 >> 0x10 | uVar2 * 0x10000);
    uVar1 = (uVar3 ^ uVar1) - (uVar3 >> 0x1c | uVar3 * 0x10);
    uVar1 = (uVar1 ^ uVar2) - (uVar1 >> 0x12 | uVar1 * 0x4000);
    if (piVar8[1] == 0) {
      puVar6 = (ulong *)(piVar8 + (ulong)((uVar1 ^ uVar3) - (uVar1 >> 8 | uVar1 * 0x1000000) &
                                         *piVar8 - 1U) * 2 + 0x10);
    }
    else {
      puVar6 = (ulong *)rht_bucket_nested(piVar8);
    }
    do {
      puVar4 = (ulong *)((ulong)puVar6 | 1);
      if ((ulong *)(*puVar6 & 0xfffffffffffffffe) != (ulong *)0x0) {
        puVar4 = (ulong *)(*puVar6 & 0xfffffffffffffffe);
      }
      for (; ((ulong)puVar4 & 1) == 0; puVar4 = (ulong *)*puVar4) {
        iVar5 = bcmp((void *)((long)puVar4 +
                             ((ulong)*(ushort *)((long)param_1 + 0x14) -
                             (ulong)*(ushort *)((long)param_1 + 0x16))),param_2,
                     (ulong)*(ushort *)((long)param_1 + 0x12));
        if (iVar5 == 0) {
          if (puVar4 == (ulong *)0x0) goto LAB_00109e44;
          lVar7 = (long)puVar4 - (ulong)*(ushort *)((long)param_1 + 0x16);
          goto LAB_00109e48;
        }
      }
    } while (puVar4 != (ulong *)((ulong)puVar6 | 1));
    DataMemoryBarrier(2,1);
    piVar8 = *(int **)(piVar8 + 0xc);
  } while (piVar8 != (int *)0x0);
LAB_00109e44:
  lVar7 = 0;
LAB_00109e48:
  __rcu_read_unlock();
  return lVar7;
}


/* ==== FUNC sgt_to_gh_sgl_desc @ 00109e7c size=264 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

uint * sgt_to_gh_sgl_desc(long *param_1,uint param_2)

{
  uint uVar1;
  code *pcVar2;
  uint *puVar3;
  ulong *puVar4;
  undefined *puVar5;
  long lVar6;
  ulong uVar7;
  ulong uVar8;
  
  if (*(uint *)((long)param_1 + 0xc) < param_2) {
    puVar5 = &DAT_00102088;
  }
  else {
    uVar7 = (ulong)param_2 << 4 | 6;
    puVar3 = (uint *)__kmalloc(uVar7,0xdc0);
    if (puVar3 != (uint *)0x0) {
      *puVar3 = param_2;
      if (param_2 == 0) {
        return puVar3;
      }
      puVar4 = (ulong *)*param_1;
      uVar8 = 0;
      while( true ) {
        lVar6 = (long)(int)uVar8;
        if (uVar7 <= (lVar6 << 4 | 6U)) break;
        *(ulong *)((long)puVar3 + lVar6 * 0x10 + 6) =
             (ulong)(uint)puVar4[1] +
             ((*puVar4 & 0x3fffffffffffffc) + (_memstart_addr >> 0xc) * 0x40) * 0x40 + 0x8000000000;
        if (uVar7 < (-(uVar8 >> 0x1f) & 0xfffffff000000000 | uVar8 << 4 | 0xe)) break;
        uVar1 = (int)uVar8 + 1;
        uVar8 = (ulong)uVar1;
        *(ulong *)((long)puVar3 + lVar6 * 0x10 + 0xe) = (ulong)*(uint *)((long)puVar4 + 0xc);
        puVar4 = (ulong *)sg_next();
        if (param_2 == uVar1) {
          return puVar3;
        }
      }
                    /* WARNING: Does not return */
      pcVar2 = (code *)SoftwareBreakpoint(1,0x109f84);
      (*pcVar2)();
    }
    puVar5 = &DAT_00102a56;
  }
  _printk(puVar5);
  return (uint *)0x0;
}


/* ==== FUNC mitee_msgq_probe @ 00109f88 size=880 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_msgq_probe(long param_1)

{
  undefined8 uVar1;
  int iVar2;
  long *plVar3;
  undefined8 *puVar4;
  undefined1 *puVar5;
  long lVar6;
  ulong uVar7;
  undefined8 uVar8;
  long local_88 [11];
  
  lVar6 = sp_el0;
  local_88[10] = *(long *)(lVar6 + 0x620);
  uVar8 = *(undefined8 *)(param_1 + 0x310);
  plVar3 = (long *)devm_kmalloc(param_1 + 0x10,0x210,0xdc0);
  if (plVar3 != (long *)0x0) {
    *plVar3 = param_1 + 0x10;
    uVar1 = _kthread_create_on_node;
    *(long **)(param_1 + 0xa8) = plVar3;
    puVar4 = (undefined8 *)kmalloc_trace(uVar1,0xdc0,0x538);
    plVar3[0x18] = (long)puVar4;
    if (puVar4 != (undefined8 *)0x0) {
      *puVar4 = 0;
      *(undefined4 *)(puVar4 + 1) = 0x20;
      *(undefined4 *)(puVar4 + 0xa3) = 0;
      memset(puVar4 + 2,0,0x504);
      __init_swait_queue_head(puVar4 + 0xa4,"&x->wait",&optee_svc_llvm_14233887936207460298);
      puVar5 = (undefined1 *)kmalloc_trace(___tracepoint_mmap_lock_start_locking,0xdc0,0x88);
      plVar3[0x19] = (long)puVar5;
      if (puVar5 != (undefined1 *)0x0) {
        *puVar5 = 0;
        *(undefined8 *)(puVar5 + 8) = 0;
        *(undefined8 *)(puVar5 + 0x10) = 0;
        *(undefined8 *)(puVar5 + 0x18) = 0;
        *(undefined8 *)(puVar5 + 0x20) = 0;
        *(undefined8 *)(puVar5 + 0x28) = 0;
        __mutex_init(puVar5 + 0x30,"&f_data->fastcall_mut",&driver_lock);
        *(undefined4 *)(puVar5 + 0x60) = 0;
        *(undefined4 *)(puVar5 + 0x68) = 0;
        __init_swait_queue_head(puVar5 + 0x70,"&x->wait",&optee_svc_llvm_14233887936207460298);
        iVar2 = of_property_read_variable_u32_array
                          (uVar8,"gunyah-shm-label",(long)plVar3 + 0x84,1,0);
        if (iVar2 < 0) {
          _dev_err(*plVar3,"failed to read label info %d\n",iVar2);
          goto LAB_0010a27c;
        }
        lVar6 = of_find_property(uVar8,"xiaomi,master",0);
        *(bool *)(plVar3 + 0x11) = lVar6 != 0;
        if (lVar6 == 0) {
          iVar2 = -0x16;
          goto LAB_0010a27c;
        }
        lVar6 = *plVar3;
        local_88[8] = 0;
        local_88[9] = 0;
        local_88[6] = 0;
        local_88[7] = 0;
        local_88[4] = 0;
        local_88[5] = 0;
        local_88[2] = 0;
        local_88[3] = 0;
        local_88[0] = 0;
        local_88[1] = 0;
        iVar2 = __of_parse_phandle_with_args
                          (*(undefined8 *)(lVar6 + 0x300),"shared-buffer",0,0,0,local_88);
        if ((iVar2 == 0) && (local_88[0] != 0)) {
          iVar2 = of_address_to_resource(local_88[0],0,plVar3 + 1);
          if (iVar2 != 0) {
            _dev_err(lVar6,"of_address_to_resource failed!\n");
            iVar2 = -0x16;
            goto LAB_0010a27c;
          }
          plVar3[0xd] = plVar3[1];
          lVar6 = (plVar3[2] - plVar3[1]) + 1;
        }
        else {
          lVar6 = dma_alloc_attrs(*plVar3,0x400000,plVar3 + 1,0xcc0,0x40);
          plVar3[0xf] = lVar6;
          if (lVar6 == 0) goto LAB_0010a278;
          plVar3[0xd] = plVar3[1];
          lVar6 = 0x400000;
          plVar3[2] = plVar3[1] + 0x3fffff;
        }
        plVar3[0xe] = lVar6;
        if ((char)plVar3[0x11] != '\0') {
          iVar2 = of_property_read_variable_u32_array
                            (uVar8,"peer-name",(undefined4 *)((long)plVar3 + 0x8c),1,0);
          if (iVar2 < 0) {
            *(undefined4 *)((long)plVar3 + 0x8c) = 0;
          }
          plVar3[0x12] = (long)mitee_msgq_rm_cb;
          *(undefined4 *)(plVar3 + 0x14) = 0x7fffffff;
          gh_rm_register_notifier();
        }
        lVar6 = gh_msgq_register(5);
        plVar3[0x16] = lVar6;
        uVar7 = kthread_create_on_node(mitee_recv_task_fn,plVar3,0xffffffff,"mitee_msgq_recv_task");
        if (uVar7 < 0xfffffffffffff001) {
          wake_up_process(uVar7);
        }
        plVar3[0x17] = uVar7;
        g_msgq_dev = plVar3;
        __mutex_init(plVar3 + 0x34,"&qdev->shm_mutex",&driver_lock);
        iVar2 = rhashtable_init(plVar3 + 0x1f,&shm_rhash_params);
        if (iVar2 != 0) {
          _printk(&DAT_0010365b,iVar2);
        }
        plVar3[0x3a] = (long)(plVar3 + 0x3a);
        plVar3[0x3b] = (long)(plVar3 + 0x3a);
        __mutex_init(plVar3 + 0x3c,"&qdev->secmem_mut",&driver_lock);
        iVar2 = 0;
        goto LAB_0010a27c;
      }
    }
  }
LAB_0010a278:
  iVar2 = -0xc;
LAB_0010a27c:
  lVar6 = sp_el0;
  if (*(long *)(lVar6 + 0x620) != local_88[10]) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar2;
}


/* ==== FUNC mitee_msgq_remove @ 0010a2fc size=372 ==== */

undefined8 mitee_msgq_remove(long param_1)

{
  long lVar1;
  long lVar2;
  long lVar3;
  long lVar4;
  int iVar5;
  long *plVar6;
  ushort local_a8 [2];
  ushort local_a4 [2];
  ulong local_a0;
  undefined8 local_98;
  undefined8 uStack_90;
  undefined8 local_88;
  undefined8 uStack_80;
  undefined8 local_78;
  undefined8 uStack_70;
  undefined8 local_68;
  undefined8 uStack_60;
  undefined8 local_58;
  undefined8 uStack_50;
  long local_48;
  
  lVar1 = sp_el0;
  local_48 = *(long *)(lVar1 + 0x620);
  plVar6 = *(long **)(param_1 + 0xa8);
  local_a4[0] = 0;
  local_a8[0] = 0;
  lVar1 = plVar6[0x18];
  lVar3 = plVar6[0x19];
  rhashtable_free_and_destroy(plVar6 + 0x1f,rh_free_fn,0);
  iVar5 = ghd_rm_get_vmid(*(undefined4 *)((long)plVar6 + 0x8c),local_a4);
  if ((iVar5 == 0) && (iVar5 = ghd_rm_get_vmid(1,local_a8), iVar5 == 0)) {
    lVar2 = plVar6[1];
    lVar4 = plVar6[2];
    local_98 = CONCAT44(7,(uint)local_a8[0]);
    local_a0 = 1L << ((ulong)local_a4[0] & 0x3f) | 1L << ((ulong)local_a8[0] & 0x3f);
    iVar5 = ghd_rm_mem_reclaim((int)plVar6[0x10],0);
    if (iVar5 != 0) {
      _printk(&DAT_00101775,"mitee_msgq_unshare_mem");
    }
    qcom_scm_assign_mem(lVar2,(lVar4 - lVar2) + 1,&local_a0,&local_98,1);
    local_58 = 0;
    uStack_50 = 0;
    local_68 = 0;
    uStack_60 = 0;
    local_78 = 0;
    uStack_70 = 0;
    local_88 = 0;
    uStack_80 = 0;
    local_98 = 0;
    uStack_90 = 0;
    iVar5 = __of_parse_phandle_with_args
                      (*(undefined8 *)(*plVar6 + 0x300),"shared-buffer",0,0,0,&local_98);
    if ((iVar5 != 0) || (local_98 == 0)) {
      complete(lVar3 + 0x68);
      complete(lVar1 + 0x518);
      kfree(lVar1);
      kfree(lVar3);
    }
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return 0;
}


/* ==== FUNC mitee_msgq_rm_cb @ 0010a474 size=324 ==== */

undefined8 mitee_msgq_rm_cb(long param_1,long param_2,short *param_3)

{
  char cVar1;
  long lVar2;
  int iVar3;
  undefined8 uVar4;
  undefined2 local_40 [2];
  short local_3c [2];
  long local_38;
  
  lVar2 = sp_el0;
  local_38 = *(long *)(lVar2 + 0x620);
  if (param_2 == 0x56100008) {
    if (((char)param_3[2] == '\v') || ((char)param_3[2] == '\x02')) {
      local_3c[0] = 0;
      local_40[0] = 0;
      iVar3 = ghd_rm_get_vmid(*(undefined4 *)(param_1 + -4),local_3c);
      if ((iVar3 == 0) && (iVar3 = ghd_rm_get_vmid(1,local_40), iVar3 == 0)) {
        if (local_3c[0] == *param_3) {
          cVar1 = (char)param_3[2];
          if (cVar1 == '\x02') {
            *(undefined4 *)(param_1 + 0x60) = 1;
            *(undefined2 *)(param_1 + 0x18) = local_40[0];
            *(short *)(param_1 + 0x1a) = local_3c[0];
            uVar4 = mitee_msgq_share_static_mem(param_1 + -0x90);
            if ((int)uVar4 != 0) {
              _printk(&DAT_00103035,"mitee_msgq_rm_cb");
              goto LAB_0010a56c;
            }
            mitee_rpc_register_callback(uVar4,0,mitee_msgq_rpc_callback);
            mitee_rpc_register_callback(0,1,mitee_msgq_rpc_callback);
            cVar1 = (char)param_3[2];
          }
          if (cVar1 == '\v') {
            mitee_msgq_unshare_static_mem(param_1 + -0x90,local_40[0],local_3c[0]);
          }
        }
      }
    }
  }
LAB_0010a56c:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return 0;
}


/* ==== FUNC mitee_recv_task_fn @ 0010a5bc size=1252 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_recv_task_fn(undefined8 *param_1)

{
  long lVar1;
  long lVar2;
  long lVar3;
  uint uVar4;
  int iVar5;
  uint uVar6;
  code *pcVar7;
  int iVar8;
  long *plVar9;
  ulong uVar10;
  undefined8 uVar11;
  uint uVar12;
  long lVar13;
  uint *puVar14;
  char *pcVar15;
  uint *puVar16;
  ulong local_70;
  long local_68;
  
  lVar13 = sp_el0;
  local_68 = *(long *)(lVar13 + 0x620);
  local_70 = 0;
  _printk(&DAT_00101b2b);
  if (param_1 == (undefined8 *)0x0) {
                    /* WARNING: Does not return */
    pcVar7 = (code *)SoftwareBreakpoint(1,0x10aa9c);
    (*pcVar7)();
  }
  plVar9 = (long *)kmalloc_trace(_platform_device_add,0xdc0,0xf0);
  if (plVar9 == (long *)0x0) {
    _dev_err(*param_1,"mitee msgq: without enough memory");
    iVar8 = -1;
  }
  else {
    uVar10 = kthread_should_stop();
    if ((uVar10 & 1) == 0) {
      do {
        uVar11 = param_1[0x16];
        plVar9[0x1c] = 0;
        plVar9[0x1d] = 0;
        plVar9[0x1a] = 0;
        plVar9[0x1b] = 0;
        plVar9[0x18] = 0;
        plVar9[0x19] = 0;
        plVar9[0x16] = 0;
        plVar9[0x17] = 0;
        plVar9[0x14] = 0;
        plVar9[0x15] = 0;
        plVar9[0x12] = 0;
        plVar9[0x13] = 0;
        plVar9[0x10] = 0;
        plVar9[0x11] = 0;
        plVar9[0xe] = 0;
        plVar9[0xf] = 0;
        plVar9[0xc] = 0;
        plVar9[0xd] = 0;
        plVar9[10] = 0;
        plVar9[0xb] = 0;
        plVar9[8] = 0;
        plVar9[9] = 0;
        plVar9[6] = 0;
        plVar9[7] = 0;
        plVar9[4] = 0;
        plVar9[5] = 0;
        plVar9[2] = 0;
        plVar9[3] = 0;
        *plVar9 = 0;
        plVar9[1] = 0;
        iVar8 = gh_msgq_recv(uVar11,plVar9,0xf0,&local_70,0);
        if ((iVar8 < 0) || (0xf0 < local_70)) {
          _dev_err(*param_1,"mitee msgq: Failed to receive the msg with status %d",iVar8);
        }
        else if (*plVar9 == 0x5147534d4f414958) {
          uVar4 = *(uint *)((long)plVar9 + 0xc);
          if (uVar4 < 0xf1) {
            switch((int)plVar9[1]) {
            case 0:
              uVar12 = *(uint *)(plVar9 + 2);
              if (uVar12 >> 0x10 == 0x8000) {
                iVar5 = *(int *)((long)plVar9 + 0x14);
                if (iVar5 == 2) {
                  if (uVar4 != 0) {
                    _printk(&DAT_00102398);
                  }
                  *(undefined4 *)(param_1 + 0x1e) = 3;
                }
                else if (iVar5 == 1) {
                  if (uVar4 != 0) {
                    _printk(&DAT_00102398);
                    uVar12 = *(uint *)(plVar9 + 2);
                  }
                  lVar13 = param_1[0xd];
                  *(uint *)(plVar9 + 2) = uVar12 | 0x8000;
                  uVar11 = param_1[0x16];
                  plVar9[5] = 5;
                  plVar9[6] = lVar13;
                  uVar4 = *(uint *)(param_1 + 0x10);
                  uVar12 = *(uint *)((long)param_1 + 0x84);
                  plVar9[1] = 0x2800000002;
                  plVar9[7] = 0x200000;
                  plVar9[8] = (ulong)uVar4;
                  plVar9[9] = (ulong)uVar12;
                  gh_msgq_send(uVar11,plVar9,0x50,0);
                  __const_udelay(0x147aeb8);
                  mitee_msgq_share_mem_contiguous
                            (param_1,param_1[0x1a],param_1[0x1b],
                             *(undefined4 *)((long)param_1 + 0xec),param_1 + 0x1d);
                  lVar13 = param_1[0x1a];
                  lVar1 = param_1[0x1b];
                  uVar11 = param_1[0x16];
                  plVar9[5] = 0xc;
                  plVar9[6] = lVar13;
                  *(uint *)(plVar9 + 2) = *(uint *)(plVar9 + 2) | 0x8000;
                  uVar4 = *(uint *)(param_1 + 0x1d);
                  uVar12 = *(uint *)((long)param_1 + 0xec);
                  plVar9[1] = 0x2800000002;
                  plVar9[7] = lVar1;
                  plVar9[8] = (ulong)uVar4;
                  plVar9[9] = (ulong)uVar12;
                  gh_msgq_send(uVar11,plVar9,0x50,0);
                }
                else if (iVar5 == 0) {
                  if (1 < *(uint *)(param_1 + 0x1e)) {
                    _dev_err(*param_1,"mitee msgq: msgq state error");
                    uVar4 = *(uint *)((long)plVar9 + 0xc);
                  }
                  if (uVar4 == 0) {
                    uVar11 = param_1[0x16];
                    *(uint *)(plVar9 + 2) = *(uint *)(plVar9 + 2) | 0x8000;
                    gh_msgq_send(uVar11,plVar9,0x28,0);
                    *(undefined4 *)(param_1 + 0x1e) = 2;
                  }
                  else {
                    _printk(&DAT_00102398);
                  }
                }
                else {
                  _printk(&DAT_001011a0);
                }
              }
              else {
                _printk(&DAT_001032a3);
              }
              break;
            case 1:
              if (*(uint *)(param_1 + 0x1e) < 2) {
                _printk(&DAT_0010352a);
              }
              _printk(&DAT_00102aaf);
              break;
            default:
              _printk(&DAT_00101b4a);
              break;
            case 4:
              if (*(int *)(param_1 + 0x1e) != 3) {
                _printk(&DAT_00102a88);
                uVar4 = *(uint *)((long)plVar9 + 0xc);
              }
              if (uVar4 == 0x28) {
                puVar14 = (uint *)param_1[0x18];
                puVar16 = puVar14 + 0x144;
                _raw_spin_lock(puVar16);
                uVar4 = *puVar14;
                uVar12 = puVar14[2];
                uVar6 = 0;
                if (uVar12 != 0) {
                  uVar6 = (uVar4 + 1) / uVar12;
                }
                uVar12 = (uVar4 + 1) - uVar6 * uVar12;
                if (uVar12 == puVar14[1]) {
LAB_0010a96c:
                  _raw_spin_unlock(puVar16);
                  _printk(&DAT_00103550);
                }
                else {
                  if (0x20 < uVar4) {
                    /* WARNING: Does not return */
                    pcVar7 = (code *)SoftwareBreakpoint(0x5512,0x10aa98);
                    (*pcVar7)();
                  }
                  *(long *)(puVar14 + (ulong)uVar4 * 10 + 4) = plVar9[5];
                  lVar13 = plVar9[8];
                  lVar2 = plVar9[9];
                  lVar1 = plVar9[6];
                  lVar3 = plVar9[7];
                  *puVar14 = uVar12;
                  *(long *)(puVar14 + (ulong)uVar4 * 10 + 10) = lVar13;
                  *(long *)(puVar14 + (ulong)uVar4 * 10 + 0xc) = lVar2;
                  *(long *)(puVar14 + (ulong)uVar4 * 10 + 6) = lVar1;
                  *(long *)(puVar14 + (ulong)uVar4 * 10 + 8) = lVar3;
                  _raw_spin_unlock(puVar16);
                  complete(puVar14 + 0x146);
                }
              }
              else {
                _printk(&DAT_00103335);
              }
              break;
            case 5:
              if (*(uint *)(param_1 + 0x1e) < 2) {
                _printk(&DAT_0010179d);
                uVar4 = *(uint *)((long)plVar9 + 0xc);
              }
              if (uVar4 == 0x28) {
                pcVar15 = (char *)param_1[0x19];
                puVar16 = (uint *)(pcVar15 + 0x60);
                _raw_spin_lock(puVar16);
                if (*pcVar15 != '\0') goto LAB_0010a96c;
                *(long *)(pcVar15 + 8) = plVar9[5];
                lVar13 = plVar9[8];
                lVar2 = plVar9[9];
                lVar1 = plVar9[6];
                lVar3 = plVar9[7];
                *pcVar15 = '\x01';
                *(long *)(pcVar15 + 0x20) = lVar13;
                *(long *)(pcVar15 + 0x28) = lVar2;
                *(long *)(pcVar15 + 0x10) = lVar1;
                *(long *)(pcVar15 + 0x18) = lVar3;
                _raw_spin_unlock(puVar16);
                complete(pcVar15 + 0x68);
              }
              else {
                _printk(&DAT_001032c3);
              }
            }
          }
          else {
            _printk(&DAT_00102e2a);
          }
        }
        else {
          _printk(&DAT_00102dfd);
        }
        uVar10 = kthread_should_stop();
      } while ((uVar10 & 1) == 0);
    }
    else {
      iVar8 = 0;
    }
    kfree(plVar9);
  }
  lVar13 = sp_el0;
  if (*(long *)(lVar13 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar8;
}


/* ==== FUNC mitee_msgq_share_static_mem @ 0010aaa0 size=48 ==== */

void mitee_msgq_share_static_mem(long param_1)

{
  mitee_msgq_share_mem_contiguous
            (param_1,*(long *)(param_1 + 8),(*(long *)(param_1 + 0x10) - *(long *)(param_1 + 8)) + 1
             ,*(undefined4 *)(param_1 + 0x84),param_1 + 0x80);
  return;
}


/* ==== FUNC mitee_msgq_rpc_callback @ 0010aad4 size=520 ==== */

void mitee_msgq_rpc_callback(ulong *param_1)

{
  long lVar1;
  long lVar2;
  int iVar3;
  undefined8 uVar4;
  long *plVar5;
  long lVar6;
  long *plVar7;
  ulong uVar8;
  ulong local_60;
  undefined8 local_58;
  uint local_50 [2];
  long local_48;
  
  lVar2 = g_msgq_dev;
  lVar1 = sp_el0;
  local_48 = *(long *)(lVar1 + 0x620);
  local_60 = 0;
  if ((int)*param_1 == 1) {
    if ((int)param_1[1] == 0) {
      uVar8 = param_1[2];
      lVar1 = g_msgq_dev + 0x1e0;
      local_60 = uVar8;
      mutex_lock(lVar1);
      plVar5 = (long *)(lVar2 + 0x1d0);
      plVar7 = plVar5;
      do {
        plVar7 = (long *)*plVar7;
        if (plVar7 == plVar5) goto LAB_0010ac14;
      } while (plVar7[-2] != uVar8);
      plVar5 = (long *)plVar7[1];
      if (((long *)*plVar5 == plVar7) && (lVar6 = *plVar7, *(long **)(lVar6 + 8) == plVar7)) {
        *(long **)(lVar6 + 8) = plVar5;
        *plVar5 = lVar6;
      }
      else {
        __list_del_entry_valid_or_report(plVar7);
      }
      *plVar7 = -0x2152ffffffffff00;
      plVar7[1] = -0x2152fffffffffede;
      plVar5 = plVar7;
LAB_0010ac14:
      mutex_unlock(lVar1);
      lVar6 = plVar5[-3];
      lVar1 = plVar5[-1];
      iVar3 = ghd_rm_mem_reclaim(uVar8 & 0xffffffff,0);
      if (iVar3 != 0) {
        _printk(&DAT_00103750,uVar8,iVar3);
      }
      local_50[1] = 7;
      local_58 = CONCAT44(local_58._4_4_,(uint)*(ushort *)(lVar2 + 0xa8));
      local_50[0] = (uint)*(ushort *)(lVar2 + 0xaa);
      iVar3 = hyp_assign_table(lVar6,local_50,1,&local_58,local_50 + 1,1);
      if (iVar3 != 0) {
        _printk(&DAT_001020bc,"assign_sgt_perm_lend",iVar3);
      }
      kfree(plVar5 + -3);
      mitee_free_memory_sgt((int)lVar1,lVar6);
      uVar4 = 0;
      goto LAB_0010ab64;
    }
  }
  else if ((int)*param_1 == 0) {
    if ((int)param_1[1] == 0) {
      uVar8 = param_1[2];
      local_58 = 0;
      iVar3 = mitee_alloc_memory_sgt((int)uVar8 + 0xfffU & 0xfffff000,&local_58);
      if ((iVar3 == 0) &&
         (uVar4 = mitee_msgq_secmem_lend(&local_60,local_58,uVar8 & 0xffffffff), (int)uVar4 == 0)) {
        *param_1 = local_60;
        param_1[1] = uVar8 & 0xffffffff;
        goto LAB_0010ab64;
      }
    }
  }
  else {
    _printk(&DAT_001025f2);
  }
  uVar4 = 0xffff0006;
LAB_0010ab64:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar4);
  }
  return;
}


/* ==== FUNC mitee_msgq_unshare_static_mem @ 0010acdc size=184 ==== */

void mitee_msgq_unshare_static_mem(long param_1,ulong param_2,ulong param_3)

{
  long lVar1;
  long lVar2;
  int iVar3;
  ulong local_38;
  uint local_30 [2];
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_30[0] = (uint)param_2 & 0xffff;
  local_38 = 1L << (param_3 & 0x3f) | 1L << (param_2 & 0x3f);
  lVar1 = *(long *)(param_1 + 8);
  lVar2 = *(long *)(param_1 + 0x10);
  local_30[1] = 7;
  iVar3 = ghd_rm_mem_reclaim(*(undefined4 *)(param_1 + 0x80),0);
  if (iVar3 != 0) {
    _printk(&DAT_00101775,"mitee_msgq_unshare_mem");
  }
  qcom_scm_assign_mem(lVar1,(lVar2 - lVar1) + 1,&local_38,local_30,1);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC mitee_msgq_share_mem_contiguous @ 0010ad94 size=492 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int mitee_msgq_share_mem_contiguous
              (long param_1,undefined8 param_2,undefined8 param_3,undefined4 param_4,
              undefined8 param_5)

{
  undefined2 uVar1;
  undefined2 uVar2;
  long lVar3;
  int iVar4;
  undefined4 *puVar5;
  undefined4 *puVar6;
  ulong local_80;
  ulong local_78;
  uint local_70 [3];
  undefined4 uStack_64;
  uint local_60 [2];
  long local_58;
  
  lVar3 = sp_el0;
  local_58 = *(long *)(lVar3 + 0x620);
  local_70[0] = (uint)*(ushort *)(param_1 + 0xa8);
  local_60[1] = 7;
  local_70[1] = 6;
  local_78 = 1L << ((ulong)*(ushort *)(param_1 + 0xa8) & 0x3f);
  local_70[2] = (uint)*(ushort *)(param_1 + 0xaa);
  uStack_64 = 6;
  local_80 = 1L << ((ulong)*(ushort *)(param_1 + 0xaa) & 0x3f) | local_78;
  local_60[0] = local_70[0];
  iVar4 = qcom_scm_assign_mem(param_2,param_3,&local_78,local_70,2);
  if (iVar4 == 0) {
    puVar5 = (undefined4 *)kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0xc);
    if (puVar5 == (undefined4 *)0x0) {
      iVar4 = -0xc;
    }
    else {
      puVar6 = (undefined4 *)kmalloc_trace(___mutex_init,0xdc0,0x16);
      if (puVar6 == (undefined4 *)0x0) {
        kfree(puVar5);
        iVar4 = -0xc;
      }
      else {
        uVar1 = *(undefined2 *)(param_1 + 0xa8);
        *puVar5 = 2;
        uVar2 = *(undefined2 *)(param_1 + 0xaa);
        *(undefined8 *)((long)puVar6 + 6) = param_2;
        *(undefined2 *)(puVar5 + 2) = uVar2;
        *puVar6 = 1;
        *(undefined8 *)((long)puVar6 + 0xe) = param_3;
        *(undefined1 *)((long)puVar5 + 6) = 6;
        *(undefined2 *)(puVar5 + 1) = uVar1;
        *(undefined1 *)((long)puVar5 + 10) = 6;
        iVar4 = ghd_rm_mem_share(0,0,param_4,puVar5,puVar6,0,param_5);
        if (iVar4 != 0) {
          _printk(&DAT_00101659,"mitee_msgq_share_mem_contiguous",param_2,param_3,iVar4);
          qcom_scm_assign_mem(param_2,param_3,&local_80,local_60,1);
        }
        kfree(puVar5);
        kfree(puVar6);
      }
    }
  }
  else {
    _printk(&DAT_00101404,"mitee_msgq_share_mem_contiguous",param_2,param_3,iVar4);
  }
  lVar3 = sp_el0;
  if (*(long *)(lVar3 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar4;
}


/* ==== FUNC rh_free_fn @ 0010af84 size=28 ==== */

void rh_free_fn(void)

{
  kfree();
  return;
}


/* ==== FUNC optee_wait_queue_init @ 0010afa4 size=68 ==== */

void optee_wait_queue_init(long param_1)

{
  __mutex_init(param_1,"&priv->mu",&driver_lock);
  *(long *)(param_1 + 0x30) = param_1 + 0x30;
  *(long *)(param_1 + 0x38) = param_1 + 0x30;
  return;
}


/* ==== FUNC optee_wait_queue_exit @ 0010afec size=4 ==== */

void optee_wait_queue_exit(void)

{
  return;
}


/* ==== FUNC mitee_rpc_callback_queue_init @ 0010aff4 size=68 ==== */

void mitee_rpc_callback_queue_init(long param_1)

{
  __mutex_init(param_1,"&queue->mut",&driver_lock);
  *(long *)(param_1 + 0x30) = param_1 + 0x30;
  *(long *)(param_1 + 0x38) = param_1 + 0x30;
  return;
}


/* ==== FUNC mitee_rpc_callback_queue_deinit @ 0010b03c size=4 ==== */

void mitee_rpc_callback_queue_deinit(void)

{
  return;
}


/* ==== FUNC optee_rpc_cmd_alloc_suppl @ 0010b044 size=164 ==== */

undefined8 optee_rpc_cmd_alloc_suppl(long *param_1,undefined8 param_2)

{
  long lVar1;
  int iVar2;
  long lVar3;
  undefined8 uVar4;
  undefined8 local_48;
  undefined8 uStack_40;
  undefined8 local_38;
  ulong local_30;
  long local_28;
  
  lVar3 = sp_el0;
  local_28 = *(long *)(lVar3 + 0x620);
  local_30 = 0;
  local_48 = 3;
  uStack_40 = 0;
  lVar3 = *(long *)(*param_1 + 200);
  local_38 = param_2;
  iVar2 = optee_supp_thrd_req(param_1,6,1,&local_48);
  if (iVar2 == 0) {
    lVar1 = lVar3 + 0xe8;
    mutex_lock(lVar1);
    uVar4 = tee_shm_get_from_id(*(undefined8 *)(lVar3 + 0x118),local_30 & 0xffffffff);
    mutex_unlock(lVar1);
  }
  else {
    uVar4 = 0xfffffffffffffff4;
  }
  lVar3 = sp_el0;
  if (*(long *)(lVar3 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar4;
}


/* ==== FUNC optee_rpc_cmd_free_suppl @ 0010b0ec size=124 ==== */

void optee_rpc_cmd_free_suppl(undefined8 param_1,long param_2)

{
  long lVar1;
  undefined8 local_48;
  undefined8 uStack_40;
  long local_38;
  undefined8 uStack_30;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_38 = (long)*(int *)(param_2 + 0x40);
  local_48 = 3;
  uStack_40 = 0;
  uStack_30 = 0;
  tee_shm_put(param_2);
  optee_supp_thrd_req(param_1,7,1,&local_48);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC mitee_rpc_register_callback @ 0010b16c size=300 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void mitee_rpc_register_callback(int param_1,int param_2,long param_3)

{
  long lVar1;
  long lVar2;
  long *plVar3;
  long *plVar4;
  long *plVar5;
  long *extraout_x9;
  long *plVar6;
  long *extraout_x10;
  long lVar7;
  
  lVar2 = optee_svc_llvm_14233887936207460298;
  lVar1 = optee_svc_llvm_14233887936207460298 + 0xa8;
  plVar3 = (long *)kmalloc_trace(___mutex_init,0xcc0,0x20);
  *(int *)(plVar3 + 3) = param_1;
  *(int *)((long)plVar3 + 0x1c) = param_2;
  plVar3[2] = param_3;
  mutex_lock(lVar1);
  plVar5 = (long *)(lVar2 + 0xd8);
  plVar6 = (long *)*plVar5;
  do {
    if (plVar6 == plVar5) {
LAB_0010b230:
      plVar6 = *(long **)(lVar2 + 0xe0);
      if (((plVar3 == plVar5) || (plVar6 == plVar3)) || ((long *)*plVar6 != plVar5)) {
        __list_add_valid_or_report(plVar3,plVar6,plVar5);
      }
      else {
        *(long **)(lVar2 + 0xe0) = plVar3;
        *plVar3 = (long)plVar5;
        plVar3[1] = (long)plVar6;
        *plVar6 = (long)plVar3;
      }
      mutex_unlock(lVar1);
      return;
    }
    if (((int)plVar6[3] == param_1) && (*(int *)((long)plVar6 + 0x1c) == param_2)) {
      plVar4 = (long *)plVar6[1];
      if (((long *)*plVar4 == plVar6) && (lVar7 = *plVar6, *(long **)(lVar7 + 8) == plVar6)) {
        *(long **)(lVar7 + 8) = plVar4;
        *plVar4 = lVar7;
      }
      else {
        __list_del_entry_valid_or_report(plVar6);
        plVar5 = extraout_x9;
        plVar6 = extraout_x10;
      }
      *plVar6 = -0x2152ffffffffff00;
      plVar6[1] = -0x2152fffffffffede;
      goto LAB_0010b230;
    }
    plVar6 = (long *)*plVar6;
  } while( true );
}


/* ==== FUNC optee_rpc_cmd @ 0010b29c size=1712 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void optee_rpc_cmd(long *param_1,long param_2,int *param_3)

{
  int *piVar1;
  undefined8 uVar2;
  int iVar3;
  ulong uVar4;
  int iVar5;
  uint uVar6;
  undefined8 uVar7;
  long *plVar8;
  long lVar9;
  undefined2 uVar10;
  code *pcVar11;
  long *plVar12;
  long lVar13;
  undefined8 *puVar14;
  undefined8 local_70;
  undefined8 local_68;
  uint local_5c;
  long local_58;
  
  lVar13 = sp_el0;
  local_58 = *(long *)(lVar13 + 0x620);
  switch(*param_3) {
  case 3:
    if ((param_3[7] == 1) && ((char)param_3[8] == '\x02')) {
      local_70 = 0;
      local_68 = 0;
      ktime_get_real_ts64(&local_70);
      param_3[5] = 0;
      *(ulong *)(param_3 + 10) = local_70;
      *(undefined8 *)(param_3 + 0xc) = local_68;
      goto LAB_0010b604;
    }
    break;
  case 4:
    if ((param_3[7] == 1) && ((char)param_3[8] == '\x01')) {
      if (*(long *)(param_3 + 10) == 1) {
        lVar13 = wq_entry_get(param_2 + 0x68,param_3[0xc]);
        if (lVar13 != 0) {
          complete(lVar13 + 0x10);
        }
      }
      else {
        if (*(long *)(param_3 + 10) != 0) break;
        param_2 = param_2 + 0x68;
        plVar8 = (long *)wq_entry_get(param_2,param_3[0xc]);
        if (plVar8 != (long *)0x0) {
          wait_for_completion(plVar8 + 2);
          mutex_lock(param_2);
          plVar12 = (long *)plVar8[1];
          if (((long *)*plVar12 == plVar8) && (lVar13 = *plVar8, *(long **)(lVar13 + 8) == plVar8))
          {
            *(long **)(lVar13 + 8) = plVar12;
            *plVar12 = lVar13;
          }
          else {
            __list_del_entry_valid_or_report(plVar8);
          }
          *plVar8 = -0x2152ffffffffff00;
          plVar8[1] = -0x2152fffffffffede;
          mutex_unlock(param_2);
          kfree(plVar8);
        }
      }
LAB_0010b730:
      param_3[5] = 0;
      goto LAB_0010b604;
    }
    break;
  case 5:
    if ((param_3[7] == 1) && ((char)param_3[8] == '\x01')) {
      msleep_interruptible(param_3[10]);
      goto LAB_0010b730;
    }
    break;
  case 6:
  case 7:
  case 8:
  case 9:
  case 10:
  case 0xb:
  case 0xc:
  case 0xd:
  case 0xe:
  case 0xf:
  case 0x10:
  case 0x11:
  case 0x12:
  case 0x13:
    goto switchD_0010b2f8_caseD_6;
  case 0x14:
    if ((param_3[7] == 1) && ((char)param_3[8] == '\x01')) {
      if (*(long *)(param_3 + 10) == 1) {
        down_write(&optee_bench_ts_rwsem);
        if (optee_bench_ts_global != 0) {
          memunmap();
        }
        optee_bench_ts_global = 0;
        up_write(&optee_bench_ts_rwsem);
        goto LAB_0010b730;
      }
      if (*(long *)(param_3 + 10) == 0) {
        uVar7 = *(undefined8 *)(param_3 + 0xc);
        uVar2 = *(undefined8 *)(param_3 + 0xe);
        down_write(&optee_bench_ts_rwsem);
        lVar13 = memremap(uVar7,uVar2,1);
        optee_bench_ts_global = lVar13;
        up_write(&optee_bench_ts_rwsem);
        if (lVar13 != 0) goto LAB_0010b730;
      }
    }
    break;
  case 0x15:
    local_70 = 0;
    lVar13 = *(long *)(*param_1 + 200);
    if (param_3[7] != 4) break;
    plVar8 = (long *)kmalloc_trace(_platform_device_alloc,0xcc0,0x80);
    if (plVar8 == (long *)0x0) goto LAB_0010b638;
    pcVar11 = *(code **)(*(long *)(lVar13 + 0x10) + 0x10);
    if (*(int *)(pcVar11 + -4) != -0x25bf7522) {
                    /* WARNING: Does not return */
      pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b4c0);
      (*pcVar11)();
    }
    iVar5 = (*pcVar11)(lVar13,plVar8,param_3[7],param_3 + 8);
    if (iVar5 != 0) {
LAB_0010b4c8:
      kfree(plVar8);
      break;
    }
    iVar5 = param_3[7];
    if (iVar5 != 0) {
      if (*plVar8 != 1) goto LAB_0010b4c8;
      if (iVar5 != 1) {
        if (plVar8[4] != 1) goto LAB_0010b4c8;
        if (iVar5 != 2) {
          if (plVar8[8] != 7) goto LAB_0010b4c8;
          if (iVar5 != 3) {
            if (plVar8[0xc] != 2) goto LAB_0010b4c8;
            if (iVar5 != 4) {
                    /* WARNING: Does not return */
              pcVar11 = (code *)SoftwareBreakpoint(0x5512,0x10b880);
              (*pcVar11)();
            }
          }
        }
      }
    }
    lVar9 = i2c_get_adapter((int)plVar8[2]);
    if (lVar9 == 0) goto LAB_0010b4c8;
    if ((*(byte *)(plVar8 + 5) & 1) != 0) {
      pcVar11 = *(code **)(*(long *)(lVar9 + 0x10) + 0x20);
      if (*(int *)(pcVar11 + -4) != -0x70861f50) {
                    /* WARNING: Does not return */
        pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b794);
        (*pcVar11)();
      }
      uVar6 = (*pcVar11)(lVar9);
      if ((uVar6 >> 1 & 1) != 0) {
        local_70 = CONCAT44(local_70._4_4_,0x100000);
        uVar10 = 0x11;
        goto LAB_0010b7a8;
      }
LAB_0010b834:
      i2c_put_adapter(lVar9);
      goto LAB_0010b4c8;
    }
    uVar10 = 1;
LAB_0010b7a8:
    uVar4 = local_70;
    local_68 = *(undefined8 *)(plVar8[0xb] + 0x10);
    local_70 = CONCAT62(local_70._2_6_,(short)plVar8[3]);
    uVar7 = local_70;
    local_70._6_2_ = SUB82(uVar4,6);
    local_70._0_4_ = (undefined4)uVar7;
    local_70._0_6_ = CONCAT24((short)plVar8[10],(undefined4)local_70);
    if (plVar8[1] != 1) {
      if (plVar8[1] != 0) goto LAB_0010b834;
      local_70._0_4_ = CONCAT22(uVar10,(short)plVar8[3]);
    }
    iVar5 = i2c_transfer(lVar9,&local_70,1);
    if (iVar5 < 0) {
      param_3[5] = -0xfff2;
    }
    else {
      iVar5 = param_3[7];
      plVar8[0xd] = local_70 >> 0x20 & 0xffff;
      pcVar11 = *(code **)(*(long *)(lVar13 + 0x10) + 8);
      if (*(int *)(pcVar11 + -4) != 0x529d0b4a) {
                    /* WARNING: Does not return */
        pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b820);
        (*pcVar11)();
      }
      iVar5 = (*pcVar11)(lVar13,param_3 + 8,iVar5,plVar8);
      if (iVar5 == 0) {
        param_3[5] = 0;
      }
      else {
        param_3[5] = -0xfffa;
      }
    }
    i2c_put_adapter(lVar9);
    goto LAB_0010b6a0;
  default:
    if (*param_3 == 0x5a) {
      iVar3 = param_3[10];
      iVar5 = param_3[0xc];
      mutex_lock(param_2 + 0xa8);
      for (puVar14 = *(undefined8 **)(param_2 + 0xd8); puVar14 != (undefined8 *)(param_2 + 0xd8);
          puVar14 = (undefined8 *)*puVar14) {
        if (((*(int *)(puVar14 + 3) == iVar5) && (*(int *)((long)puVar14 + 0x1c) == iVar3)) &&
           (pcVar11 = (code *)puVar14[2], pcVar11 != (code *)0x0)) {
          if (iVar3 != 3) {
            if (*(int *)(pcVar11 + -4) != -0x1edc465d) {
                    /* WARNING: Does not return */
              pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b764);
              (*pcVar11)();
            }
            iVar5 = (*pcVar11)(param_3 + 10,0,0,0);
            param_3[5] = iVar5;
            break;
          }
          local_5c = 0;
          if (param_3 == (int *)0x0) {
LAB_0010b900:
            iVar5 = -0x16;
          }
          else {
            piVar1 = (int *)0x0;
            if ((char)param_3[0x10] != '\0') {
              piVar1 = param_3 + 0x12;
            }
            if ((char)param_3[0x18] == '\0') {
              uVar7 = 0;
              iVar5 = 0;
LAB_0010b888:
              if (*(int *)(pcVar11 + -4) != -0x1edc465d) {
                    /* WARNING: Does not return */
                pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b8a8);
                (*pcVar11)();
              }
              iVar5 = (*pcVar11)(piVar1,uVar7,iVar5,&local_5c);
              param_3[5] = iVar5;
              *(ulong *)(param_3 + 0x1c) = (ulong)local_5c;
              break;
            }
            lVar13 = *(long *)(param_3 + 0x1e);
            local_70 = 0;
            if (lVar13 == 0) {
              _printk(&DAT_00101b6c,"optee_msg_arg_to_callback_para");
              goto LAB_0010b900;
            }
            iVar5 = tee_shm_get_pa(lVar13,0,&local_70);
            if (iVar5 == 0) {
              uVar7 = tee_shm_get_va(lVar13,*(long *)(param_3 + 0x1a) - local_70);
              iVar5 = param_3[0x1c];
              pcVar11 = (code *)puVar14[2];
              goto LAB_0010b888;
            }
            _printk(&DAT_001019d7,"optee_msg_arg_to_callback_para",iVar5);
          }
          _printk(&DAT_00101e16,"handle_rpc_cmd_callback",iVar5);
          param_3[5] = -0xfffa;
          break;
        }
      }
      mutex_unlock(param_2 + 0xa8);
      goto LAB_0010b604;
    }
switchD_0010b2f8_caseD_6:
    param_3[6] = 2;
    plVar8 = (long *)__kmalloc((ulong)(uint)param_3[7] << 5,0xcc0);
    if (plVar8 == (long *)0x0) {
LAB_0010b638:
      param_3[5] = -0xfff4;
      goto LAB_0010b604;
    }
    pcVar11 = *(code **)(*(long *)(param_2 + 0x10) + 0x10);
    if (*(int *)(pcVar11 + -4) != -0x25bf7522) {
                    /* WARNING: Does not return */
      pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b448);
      (*pcVar11)();
    }
    iVar5 = (*pcVar11)(param_2,plVar8,param_3[7],param_3 + 8);
    if (iVar5 == 0) {
      iVar5 = optee_supp_thrd_req(param_1,*param_3,param_3[7],plVar8);
      param_3[5] = iVar5;
      pcVar11 = *(code **)(*(long *)(param_2 + 0x10) + 8);
      if (*(int *)(pcVar11 + -4) != 0x529d0b4a) {
                    /* WARNING: Does not return */
        pcVar11 = (code *)SoftwareBreakpoint(0x8228,0x10b690);
        (*pcVar11)();
      }
      iVar5 = (*pcVar11)(param_2,param_3 + 8,param_3[7],plVar8);
      if (iVar5 != 0) goto LAB_0010b698;
    }
    else {
LAB_0010b698:
      param_3[5] = -0xfffa;
    }
LAB_0010b6a0:
    kfree(plVar8);
    goto LAB_0010b604;
  }
  param_3[5] = -0xfffa;
LAB_0010b604:
  lVar13 = sp_el0;
  if (*(long *)(lVar13 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC wq_entry_get @ 0010b94c size=220 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long * wq_entry_get(long param_1,int param_2)

{
  long *plVar1;
  long *plVar2;
  long *plVar3;
  
  mutex_lock();
  plVar1 = (long *)(param_1 + 0x30);
  plVar3 = plVar1;
  do {
    plVar3 = (long *)*plVar3;
    if (plVar3 == plVar1) {
      plVar3 = (long *)kmalloc_trace(_destroy_workqueue,0xcc0,0x38);
      if (plVar3 != (long *)0x0) {
        *(undefined4 *)(plVar3 + 2) = 0;
        __init_swait_queue_head(plVar3 + 3,"&x->wait",&optee_svc_llvm_14233887936207460298);
        plVar2 = *(long **)(param_1 + 0x38);
        *(int *)(plVar3 + 6) = param_2;
        if (((plVar3 == plVar1) || (plVar2 == plVar3)) || ((long *)*plVar2 != plVar1)) {
          __list_add_valid_or_report(plVar3,plVar2,plVar1);
        }
        else {
          *(long **)(param_1 + 0x38) = plVar3;
          *plVar3 = (long)plVar1;
          plVar3[1] = (long)plVar2;
          *plVar2 = (long)plVar3;
        }
      }
      break;
    }
  } while ((int)plVar3[6] != param_2);
  mutex_unlock(param_1);
  return plVar3;
}


/* ==== FUNC optee_supp_init @ 0010ba2c size=172 ==== */

void optee_supp_init(undefined8 *param_1)

{
  undefined8 *puVar1;
  
  param_1[0xf] = 0;
  param_1[0x10] = 0;
  param_1[0xc] = 0;
  param_1[0xd] = 0;
  param_1[10] = 0;
  param_1[0xb] = 0;
  param_1[9] = 0;
  param_1[6] = 0;
  param_1[7] = 0;
  param_1[4] = 0;
  param_1[5] = 0;
  param_1[2] = 0;
  param_1[3] = 0;
  *param_1 = 0;
  param_1[1] = 0;
  puVar1 = param_1 + 8;
  *puVar1 = 0;
  param_1[0xe] = 0;
  __mutex_init(param_1,"&supp->mutex",&driver_lock);
  *(undefined4 *)(param_1 + 0xd) = 0;
  __init_swait_queue_head(param_1 + 0xe,"&x->wait",&optee_svc_llvm_14233887936207460298);
  param_1[0xc] = 0;
  param_1[10] = 0x800000400000000;
  param_1[0xb] = 0;
  *puVar1 = puVar1;
  param_1[9] = puVar1;
  *(undefined4 *)(param_1 + 7) = 0xffffffff;
  return;
}


/* ==== FUNC optee_supp_uninit @ 0010badc size=32 ==== */

void optee_supp_uninit(long param_1)

{
  idr_destroy(param_1 + 0x50);
  return;
}


/* ==== FUNC optee_supp_release @ 0010bb00 size=324 ==== */

void optee_supp_release(long param_1)

{
  long lVar1;
  undefined8 *puVar2;
  undefined8 *puVar3;
  long lVar4;
  undefined8 *puVar5;
  undefined8 *extraout_x9;
  int local_4c;
  long local_48;
  
  lVar1 = sp_el0;
  local_48 = *(long *)(lVar1 + 0x620);
  mutex_lock();
  lVar1 = param_1 + 0x50;
  local_4c = 0;
  lVar4 = idr_get_next(lVar1,&local_4c);
  if (lVar4 != 0) {
    do {
      idr_remove(lVar1,(long)local_4c);
      *(undefined4 *)(lVar4 + 0x18) = 0xffff000e;
      complete(lVar4 + 0x30);
      local_4c = local_4c + 1;
      lVar4 = idr_get_next(lVar1,&local_4c);
    } while (lVar4 != 0);
  }
  puVar5 = *(undefined8 **)(param_1 + 0x40);
  while (puVar5 != (undefined8 *)(param_1 + 0x40)) {
    puVar2 = (undefined8 *)*puVar5;
    puVar3 = (undefined8 *)puVar5[1];
    if (((undefined8 *)*puVar3 == puVar5) && ((undefined8 *)puVar2[1] == puVar5)) {
      puVar2[1] = puVar3;
      *puVar3 = puVar2;
    }
    else {
      __list_del_entry_valid_or_report(puVar5);
      puVar5 = extraout_x9;
    }
    *(undefined1 *)(puVar5 + 2) = 0;
    *puVar5 = 0xdead000000000100;
    puVar5[1] = 0xdead000000000122;
    *(undefined4 *)(puVar5 + 3) = 0xffff000e;
    complete(puVar5 + 6);
    puVar5 = puVar2;
  }
  *(undefined8 *)(param_1 + 0x30) = 0;
  *(undefined4 *)(param_1 + 0x38) = 0xffffffff;
  mutex_unlock(param_1);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC optee_supp_thrd_req @ 0010bc48 size=432 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined4 optee_supp_thrd_req(long *param_1,undefined4 param_2,long param_3,long param_4)

{
  long lVar1;
  int iVar2;
  long *plVar3;
  long *plVar4;
  long *plVar5;
  undefined4 uVar6;
  long lVar7;
  
  lVar7 = *(long *)(*param_1 + 200);
  if ((*(long *)(lVar7 + 0x118) == 0) && (*(char *)((long)param_1 + 0x15) != '\0')) {
    uVar6 = 0xffff000e;
  }
  else {
    plVar3 = (long *)kmalloc_trace(_memstart_addr,0xdc0,0x50);
    if (plVar3 == (long *)0x0) {
      uVar6 = 0xffff000c;
    }
    else {
      lVar1 = lVar7 + 0xe8;
      *(undefined4 *)(plVar3 + 6) = 0;
      __init_swait_queue_head(plVar3 + 7,"&x->wait",&optee_svc_llvm_14233887936207460298);
      *(undefined4 *)((long)plVar3 + 0x14) = param_2;
      plVar3[4] = param_3;
      plVar3[5] = param_4;
      mutex_lock(lVar1);
      plVar5 = (long *)(lVar7 + 0x128);
      plVar4 = *(long **)(lVar7 + 0x130);
      if (((plVar3 == plVar5) || (plVar4 == plVar3)) || ((long *)*plVar4 != plVar5)) {
        __list_add_valid_or_report(plVar3);
      }
      else {
        *(long **)(lVar7 + 0x130) = plVar3;
        *plVar3 = (long)plVar5;
        plVar3[1] = (long)plVar4;
        *plVar4 = (long)plVar3;
      }
      *(undefined1 *)(plVar3 + 2) = 1;
      mutex_unlock(lVar1);
      complete(lVar7 + 0x150);
      while (iVar2 = wait_for_completion_interruptible(plVar3 + 6), iVar2 != 0) {
        mutex_lock(lVar1);
        if (*(long *)(lVar7 + 0x118) == 0) {
          if ((char)plVar3[2] != '\0') {
            plVar5 = (long *)plVar3[1];
            if (((long *)*plVar5 == plVar3) && (lVar7 = *plVar3, *(long **)(lVar7 + 8) == plVar3)) {
              *(long **)(lVar7 + 8) = plVar5;
              *plVar5 = lVar7;
            }
            else {
              __list_del_entry_valid_or_report(plVar3);
            }
            *(undefined1 *)(plVar3 + 2) = 0;
            *plVar3 = -0x2152ffffffffff00;
            plVar3[1] = -0x2152fffffffffede;
          }
          mutex_unlock(lVar1);
          uVar6 = 0xffff000e;
          *(undefined4 *)(plVar3 + 3) = 0xffff000e;
          goto LAB_0010bdb8;
        }
        mutex_unlock(lVar1);
      }
      uVar6 = (undefined4)plVar3[3];
LAB_0010bdb8:
      kfree(plVar3);
    }
  }
  return uVar6;
}


/* ==== FUNC optee_supp_recv @ 0010bdfc size=584 ==== */

ulong optee_supp_recv(long *param_1,undefined4 *param_2,uint *param_3,long *param_4)

{
  long lVar1;
  undefined8 *puVar2;
  bool bVar3;
  int iVar4;
  uint uVar5;
  long *plVar6;
  long lVar7;
  long lVar8;
  long *plVar9;
  long lVar10;
  
  if (*param_3 == 0) {
LAB_0010bf88:
    plVar9 = (long *)0xffffffea;
  }
  else {
    lVar7 = (ulong)*param_3 * 0x20;
    lVar8 = 0;
    lVar10 = *(long *)(*param_1 + 200);
    lVar1 = lVar10 + 0xe8;
    do {
      if (*(byte *)((long)param_4 + lVar8) - 5 < 3) {
        if (*(long *)((long)param_4 + lVar8 + 0x18) != 0) {
          tee_shm_put();
        }
      }
      lVar8 = lVar8 + 0x20;
    } while (lVar7 != lVar8);
    lVar8 = 0;
    do {
      if ((*(ulong *)((long)param_4 + lVar8) | 0x100) != 0x100) goto LAB_0010bf88;
      lVar8 = lVar8 + 0x20;
    } while (lVar7 != lVar8);
    lVar8 = *param_4;
    puVar2 = (undefined8 *)(lVar10 + 0x128);
    bVar3 = lVar8 == 0x100;
    do {
      mutex_lock(lVar1);
      if (*(int *)(lVar10 + 0x120) != -1) {
LAB_0010bf90:
        plVar9 = (long *)0xffffffffffffffea;
LAB_0010bfa4:
        mutex_unlock(lVar1);
        goto LAB_0010bfac;
      }
      if (puVar2 != (undefined8 *)*puVar2) {
        plVar9 = (long *)*puVar2;
        if ((ulong)(long)(int)(*param_3 - (uint)bVar3) < (ulong)plVar9[4]) goto LAB_0010bf90;
        uVar5 = idr_alloc(lVar10 + 0x138,plVar9,1,0,0xcc0);
        if ((int)uVar5 < 0) {
          plVar9 = (long *)0xfffffffffffffff4;
          goto LAB_0010bfa4;
        }
        plVar6 = (long *)plVar9[1];
        if (((long *)*plVar6 == plVar9) && (lVar7 = *plVar9, *(long **)(lVar7 + 8) == plVar9)) {
          *(long **)(lVar7 + 8) = plVar6;
          *plVar6 = lVar7;
        }
        else {
          __list_del_entry_valid_or_report(plVar9);
        }
        *(undefined1 *)(plVar9 + 2) = 0;
        *plVar9 = -0x2152ffffffffff00;
        plVar9[1] = -0x2152fffffffffede;
        mutex_unlock(lVar1);
        if (plVar9 == (long *)0x0) goto LAB_0010becc;
        if (plVar9 < (long *)0xfffffffffffff001) {
          if (lVar8 == 0x100) {
            param_4[2] = 0;
            param_4[3] = 0;
            *param_4 = 0x103;
            param_4[1] = (ulong)uVar5;
          }
          else {
            mutex_lock(lVar1);
            *(uint *)(lVar10 + 0x120) = uVar5;
            mutex_unlock(lVar1);
          }
          *param_2 = *(undefined4 *)((long)plVar9 + 0x14);
          *param_3 = (int)plVar9[4] + (uint)bVar3;
          memcpy(param_4 + (ulong)bVar3 * 4,(void *)plVar9[5],plVar9[4] << 5);
          plVar9 = (long *)0x0;
        }
        goto LAB_0010bfac;
      }
      mutex_unlock(lVar1);
LAB_0010becc:
      iVar4 = wait_for_completion_interruptible(lVar10 + 0x150);
    } while (iVar4 == 0);
    plVar9 = (long *)0xfffffe00;
  }
LAB_0010bfac:
  return (ulong)plVar9 & 0xffffffff;
}


/* ==== FUNC optee_supp_send @ 0010c04c size=396 ==== */

ulong optee_supp_send(long *param_1,undefined4 param_2,uint param_3,long *param_4)

{
  int iVar1;
  long lVar2;
  ulong uVar3;
  long lVar4;
  ulong uVar5;
  long lVar6;
  long lVar7;
  
  lVar6 = *(long *)(*param_1 + 200);
  lVar4 = lVar6 + 0xe8;
  mutex_lock(lVar4);
  if (param_3 == 0) {
LAB_0010c124:
    uVar3 = 0xffffffffffffffea;
  }
  else {
    iVar1 = *(int *)(lVar6 + 0x120);
    if (iVar1 == -1) {
      if (*param_4 != 0x103) goto LAB_0010c124;
      iVar1 = (int)param_4[1];
      lVar7 = 1;
    }
    else {
      lVar7 = 0;
    }
    uVar3 = idr_find(lVar6 + 0x138,(long)iVar1);
    if (uVar3 != 0) {
      if ((ulong)param_3 - lVar7 == *(long *)(uVar3 + 0x20)) {
        idr_remove(lVar6 + 0x138,(long)iVar1);
        *(undefined4 *)(lVar6 + 0x120) = 0xffffffff;
        mutex_unlock(lVar4);
        if (uVar3 < 0xfffffffffffff001) {
          if (*(long *)(uVar3 + 0x20) != 0) {
            lVar4 = 0;
            uVar5 = 0;
            do {
              lVar6 = *(long *)(uVar3 + 0x28);
              if (*(byte *)(lVar6 + lVar4) - 6 < 2) {
                *(undefined8 *)(lVar6 + lVar4 + 0x10) =
                     *(undefined8 *)((long)param_4 + lVar4 + lVar7 * 0x20 + 0x10);
              }
              else if (*(byte *)(lVar6 + lVar4) - 2 < 2) {
                lVar2 = lVar4 + lVar7 * 0x20;
                lVar6 = lVar6 + lVar4;
                *(undefined8 *)(lVar6 + 8) = *(undefined8 *)((long)param_4 + lVar2 + 8);
                *(undefined8 *)(lVar6 + 0x10) = *(undefined8 *)((long)param_4 + lVar2 + 0x10);
                *(undefined8 *)(lVar6 + 0x18) = *(undefined8 *)((long)param_4 + lVar2 + 0x18);
              }
              uVar5 = uVar5 + 1;
              lVar4 = lVar4 + 0x20;
            } while (uVar5 < *(ulong *)(uVar3 + 0x20));
          }
          *(undefined4 *)(uVar3 + 0x18) = param_2;
          complete(uVar3 + 0x30);
          uVar3 = 0;
        }
        goto LAB_0010c1a0;
      }
      goto LAB_0010c124;
    }
    uVar3 = 0xfffffffffffffffe;
  }
  mutex_unlock(lVar4);
LAB_0010c1a0:
  return uVar3 & 0xffffffff;
}


/* ==== FUNC teedev_open @ 0010c1dc size=272 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long * teedev_open(long param_1)

{
  long lVar1;
  int iVar2;
  long *plVar3;
  long lVar4;
  code *pcVar5;
  
  lVar1 = param_1 + 0x488;
  mutex_lock(lVar1);
  if (*(long *)(param_1 + 0x20) == 0) {
    mutex_unlock(lVar1);
    plVar3 = (long *)0xffffffffffffffea;
  }
  else {
    *(long *)(param_1 + 0x460) = *(long *)(param_1 + 0x460) + 1;
    mutex_unlock(lVar1);
    plVar3 = (long *)kmalloc_trace(___mutex_init,0xdc0,0x18);
    if (plVar3 == (long *)0x0) {
      iVar2 = -0xc;
    }
    else {
      *(undefined4 *)(plVar3 + 2) = 1;
      lVar4 = *(long *)(param_1 + 0x20);
      *plVar3 = param_1;
      pcVar5 = *(code **)(*(long *)(lVar4 + 8) + 8);
      if (*(int *)(pcVar5 + -4) != -0x41aaeada) {
                    /* WARNING: Does not return */
        pcVar5 = (code *)SoftwareBreakpoint(0x8228,0x10c26c);
        (*pcVar5)();
      }
      iVar2 = (*pcVar5)(plVar3);
      if (iVar2 == 0) {
        return plVar3;
      }
    }
    kfree(plVar3);
    mutex_lock(lVar1);
    if (*(long *)(param_1 + 0x20) == 0) {
                    /* WARNING: Does not return */
      pcVar5 = (code *)SoftwareBreakpoint(0x800,0x10c2ec);
      (*pcVar5)();
    }
    lVar4 = *(long *)(param_1 + 0x460) + -1;
    *(long *)(param_1 + 0x460) = lVar4;
    if (lVar4 == 0) {
      *(undefined8 *)(param_1 + 0x20) = 0;
      complete(param_1 + 0x468);
    }
    mutex_unlock(lVar1);
    plVar3 = (long *)(long)iVar2;
  }
  return plVar3;
}


/* ==== FUNC tee_device_get @ 0010c2f4 size=88 ==== */

bool tee_device_get(long param_1)

{
  long lVar1;
  
  mutex_lock(param_1 + 0x488);
  lVar1 = *(long *)(param_1 + 0x20);
  if (lVar1 != 0) {
    *(long *)(param_1 + 0x460) = *(long *)(param_1 + 0x460) + 1;
  }
  mutex_unlock(param_1 + 0x488);
  return lVar1 != 0;
}


/* ==== FUNC tee_device_put @ 0010c350 size=96 ==== */

void tee_device_put(long param_1)

{
  long lVar1;
  code *pcVar2;
  
  mutex_lock(param_1 + 0x488);
  if (*(long *)(param_1 + 0x20) == 0) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x800,0x10c3b0);
    (*pcVar2)();
  }
  lVar1 = *(long *)(param_1 + 0x460) + -1;
  *(long *)(param_1 + 0x460) = lVar1;
  if (lVar1 == 0) {
    *(undefined8 *)(param_1 + 0x20) = 0;
    complete(param_1 + 0x468);
  }
  mutex_unlock(param_1 + 0x488);
  return;
}


/* ==== FUNC teedev_ctx_get @ 0010c3b8 size=96 ==== */

void teedev_ctx_get(long param_1)

{
  uint *puVar1;
  uint uVar2;
  char cVar3;
  bool bVar4;
  undefined8 uVar5;
  
  if (*(char *)(param_1 + 0x14) == '\0') {
    puVar1 = (uint *)(param_1 + 0x10);
    Hint_Prefetch(puVar1,2,0,1);
    do {
      uVar2 = *puVar1;
      cVar3 = '\x01';
      bVar4 = (bool)ExclusiveMonitorPass(puVar1,0x10);
      if (bVar4) {
        *puVar1 = uVar2 + 1;
        cVar3 = ExclusiveMonitorsStatus();
      }
    } while (cVar3 != '\0');
    if (uVar2 == 0) {
      uVar5 = 2;
    }
    else {
      if (-1 < (int)(uVar2 + 1 | uVar2)) {
        return;
      }
      uVar5 = 1;
    }
    refcount_warn_saturate(puVar1,uVar5);
  }
  return;
}


/* ==== FUNC teedev_ctx_put @ 0010c428 size=172 ==== */

void teedev_ctx_put(long *param_1)

{
  long *plVar1;
  int iVar2;
  char cVar3;
  bool bVar4;
  code *pcVar5;
  
  if (*(char *)((long)param_1 + 0x14) == '\0') {
    plVar1 = param_1 + 2;
    Hint_Prefetch(plVar1,2,0,1);
    do {
      iVar2 = (int)*plVar1;
      cVar3 = '\x01';
      bVar4 = (bool)ExclusiveMonitorPass(plVar1,0x10);
      if (bVar4) {
        *(int *)plVar1 = iVar2 + -1;
        cVar3 = ExclusiveMonitorsStatus();
      }
    } while (cVar3 != '\0');
    if (iVar2 == 1) {
      DataMemoryBarrier(2,1);
      *(undefined1 *)((long)param_1 + 0x14) = 1;
      pcVar5 = *(code **)(*(long *)(*(long *)(*param_1 + 0x20) + 8) + 0x10);
      if (*(int *)(pcVar5 + -4) != 0x585d8d61) {
                    /* WARNING: Does not return */
        pcVar5 = (code *)SoftwareBreakpoint(0x8228,0x10c490);
        (*pcVar5)();
      }
      (*pcVar5)(param_1);
      kfree(param_1);
    }
    else if (iVar2 < 1) {
      refcount_warn_saturate(plVar1,3);
    }
  }
  return;
}


/* ==== FUNC teedev_close_context @ 0010c4e8 size=236 ==== */

void teedev_close_context(long *param_1)

{
  long *plVar1;
  int iVar2;
  char cVar3;
  bool bVar4;
  long lVar5;
  code *pcVar6;
  long lVar7;
  
  lVar7 = *param_1;
  if (*(char *)((long)param_1 + 0x14) == '\0') {
    plVar1 = param_1 + 2;
    Hint_Prefetch(plVar1,2,0,1);
    do {
      iVar2 = (int)*plVar1;
      cVar3 = '\x01';
      bVar4 = (bool)ExclusiveMonitorPass(plVar1,0x10);
      if (bVar4) {
        *(int *)plVar1 = iVar2 + -1;
        cVar3 = ExclusiveMonitorsStatus();
      }
    } while (cVar3 != '\0');
    if (iVar2 == 1) {
      DataMemoryBarrier(2,1);
      *(undefined1 *)((long)param_1 + 0x14) = 1;
      pcVar6 = *(code **)(*(long *)(*(long *)(*param_1 + 0x20) + 8) + 0x10);
      if (*(int *)(pcVar6 + -4) != 0x585d8d61) {
                    /* WARNING: Does not return */
        pcVar6 = (code *)SoftwareBreakpoint(0x8228,0x10c554);
        (*pcVar6)();
      }
      (*pcVar6)(param_1);
      kfree(param_1);
    }
    else if (iVar2 < 1) {
      refcount_warn_saturate(plVar1,3);
    }
  }
  mutex_lock(lVar7 + 0x488);
  if (*(long *)(lVar7 + 0x20) == 0) {
                    /* WARNING: Does not return */
    pcVar6 = (code *)SoftwareBreakpoint(0x800,0x10c5d8);
    (*pcVar6)();
  }
  lVar5 = *(long *)(lVar7 + 0x460) + -1;
  *(long *)(lVar7 + 0x460) = lVar5;
  if (lVar5 == 0) {
    *(undefined8 *)(lVar7 + 0x20) = 0;
    complete(lVar7 + 0x468);
  }
  mutex_unlock(lVar7 + 0x488);
  return;
}


/* ==== FUNC tee_session_calc_client_uuid @ 0010c5ec size=612 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

ulong tee_session_calc_client_uuid(undefined8 *param_1,uint param_2,uint *param_3)

{
  uint uVar1;
  long lVar2;
  undefined8 uVar3;
  code *pcVar4;
  int iVar5;
  char *__s;
  uint *puVar6;
  undefined8 *puVar7;
  ulong uVar8;
  char *__format;
  ulong uVar9;
  undefined8 local_60;
  undefined8 local_58;
  undefined4 local_50;
  long local_48;
  
  uVar3 = _pin_user_pages_fast;
  lVar2 = sp_el0;
  local_48 = *(long *)(lVar2 + 0x620);
  if ((param_2 & 0x7fffffff) == 0) {
    uVar9 = 0;
    *param_1 = _uuid_null;
    param_1[1] = uVar3;
    goto LAB_0010c7fc;
  }
  __s = (char *)kmalloc_trace(_platform_device_alloc,0xdc0,0x80);
  if (__s == (char *)0x0) {
    uVar9 = 0xfffffff4;
    goto LAB_0010c7fc;
  }
  if (param_2 == 2) {
    uVar1 = *param_3;
    if ((uVar1 != 0xffffffff) && (iVar5 = in_egroup_p(uVar1), iVar5 != 0)) {
      __format = "gid=%x";
      goto LAB_0010c6c0;
    }
    uVar9 = 0xffffffff;
  }
  else if (param_2 == 1) {
    lVar2 = sp_el0;
    __format = "uid=%x";
    uVar1 = *(uint *)(*(long *)(lVar2 + 0x820) + 0x18);
LAB_0010c6c0:
    iVar5 = snprintf(__s,0x80,__format,(ulong)uVar1);
    if (iVar5 < 0x80) {
      local_50 = 0;
      local_60 = 0;
      local_58 = 0;
      puVar6 = (uint *)crypto_alloc_shash(&DAT_00102f45,0,0);
      if (puVar6 < (uint *)0xfffffffffffff001) {
        puVar7 = (undefined8 *)__kmalloc((ulong)*puVar6 + 8,0xdc0);
        if (puVar7 == (undefined8 *)0x0) {
          uVar9 = 0xfffffff4;
        }
        else {
          *puVar7 = puVar6;
          if ((puVar6[3] & 1) == 0) {
            if (*(int *)(*(code **)(*(long *)(puVar6 + 8) + -0x78) + -4) != 0x3f41a66) {
                    /* WARNING: Does not return */
              pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x10c750);
              (*pcVar4)();
            }
            uVar9 = (**(code **)(*(long *)(puVar6 + 8) + -0x78))(puVar7);
            if ((((int)uVar9 < 0) ||
                (uVar9 = crypto_shash_update(puVar7,&tee_client_uuid_ns,0x10), (int)uVar9 < 0)) ||
               (uVar9 = crypto_shash_update(puVar7,__s,iVar5), (int)uVar9 < 0)) {
              uVar9 = uVar9 & 0xffffffff;
            }
            else {
              uVar8 = crypto_shash_final(puVar7,&local_60);
              uVar9 = uVar8 & 0xffffffff;
              if (-1 < (int)uVar8) {
                *param_1 = local_60;
                param_1[1] = local_58;
                *(byte *)((long)param_1 + 6) = local_60._6_1_ & 0xf | 0x50;
                *(byte *)(param_1 + 1) = (byte)local_58 & 0x3f | 0x80;
              }
            }
          }
          else {
            uVar9 = 0xffffff82;
          }
          kfree(puVar7);
        }
        crypto_destroy_tfm(puVar6,puVar6 + 2);
      }
      else {
        _printk(&DAT_00101b9b,"uuid_v5");
        uVar9 = (ulong)puVar6 & 0xffffffff;
      }
    }
    else {
      uVar9 = 0xfffffff9;
    }
  }
  else {
    uVar9 = 0xffffffea;
  }
  kfree(__s);
LAB_0010c7fc:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar9;
}


/* ==== FUNC tee_device_alloc @ 0010c854 size=760 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

char * tee_device_alloc(long *param_1,undefined8 param_2,long param_3,undefined8 param_4)

{
  ulong *puVar1;
  char *pcVar2;
  char cVar3;
  bool bVar4;
  undefined8 uVar5;
  int iVar6;
  char *param0;
  ulong uVar7;
  uint uVar8;
  long *plVar9;
  long lVar10;
  char *pcVar11;
  int iVar12;
  
  if ((((param_1 == (long *)0x0) || (*param_1 == 0)) ||
      (plVar9 = (long *)param_1[1], plVar9 == (long *)0x0)) || ((*plVar9 == 0 || (plVar9[1] == 0))))
  {
    return (char *)0xffffffffffffffea;
  }
  if (param_3 == 0) {
    return (char *)0xffffffffffffffea;
  }
  if (plVar9[2] == 0) {
    return (char *)0xffffffffffffffea;
  }
  param0 = (char *)kmalloc_trace(_kthread_create_on_node,0xdc0,0x4d8);
  if (param0 != (char *)0x0) {
    uVar8 = *(uint *)(param_1 + 3) & 1;
    iVar6 = 0x10;
    if (uVar8 != 0) {
      iVar6 = 0x20;
    }
    _raw_spin_lock(&driver_lock);
    uVar7 = _find_next_zero_bit(&dev_mask,iVar6,uVar8 * 0x10);
    iVar12 = (int)uVar7;
    *(int *)(param0 + 0x28) = iVar12;
    if (iVar12 < iVar6) {
      puVar1 = (ulong *)(&dev_mask + (uVar7 >> 6 & 0x3ffffff) * 8);
      Hint_Prefetch(puVar1,2,0,1);
      do {
        cVar3 = '\x01';
        bVar4 = (bool)ExclusiveMonitorPass(puVar1,0x10);
        if (bVar4) {
          *puVar1 = *puVar1 | 1L << (uVar7 & 0x3f);
          cVar3 = ExclusiveMonitorsStatus();
        }
      } while (cVar3 != '\0');
      _raw_spin_unlock(&driver_lock);
      pcVar11 = "";
      if ((*(uint *)(param_1 + 3) & 1) != 0) {
        pcVar11 = "priv";
      }
      snprintf(param0,0x20,"tee%s%d",pcVar11,iVar12 + uVar8 * -0x10);
      uVar8 = tee_devt;
      uVar5 = tee_class;
      *(undefined8 *)(param0 + 0x90) = param_2;
      *(undefined8 *)(param0 + 0x360) = uVar5;
      *(code **)(param0 + 0x370) = tee_release_device;
      *(uint *)(param0 + 0x340) = uVar8 & 0xfff00000 | *(uint *)(param0 + 0x28);
      iVar6 = dev_set_name(param0 + 0x30,&DAT_00102200,param0);
      if (iVar6 == 0) {
        cdev_init(param0 + 0x3d8,&tee_fops);
        lVar10 = param_1[2];
        *(undefined8 *)(param0 + 200) = param_4;
        *(long *)(param0 + 0x438) = lVar10;
        device_initialize(param0 + 0x30);
        param0[0x460] = '\x01';
        param0[0x461] = '\0';
        param0[0x462] = '\0';
        param0[0x463] = '\0';
        param0[0x464] = '\0';
        param0[0x465] = '\0';
        param0[0x466] = '\0';
        param0[0x467] = '\0';
        param0[0x468] = '\0';
        param0[0x469] = '\0';
        param0[0x46a] = '\0';
        param0[0x46b] = '\0';
        __init_swait_queue_head(param0 + 0x470,"&x->wait",&optee_svc_llvm_14233887936207460298);
        __mutex_init(param0 + 0x488,"&teedev->mutex",&tee_device_alloc___key);
        param0[0x4c0] = '\0';
        param0[0x4c1] = '\0';
        param0[0x4c2] = '\0';
        param0[0x4c3] = '\0';
        param0[0x4c4] = '\0';
        param0[0x4c5] = '\0';
        param0[0x4c6] = '\0';
        param0[0x4c7] = '\0';
        param0[0x4c8] = '\0';
        param0[0x4c9] = '\0';
        param0[0x4ca] = '\0';
        param0[0x4cb] = '\0';
        param0[0x4cc] = '\0';
        param0[0x4cd] = '\0';
        param0[0x4ce] = '\0';
        param0[0x4cf] = '\0';
        param0[0x4b8] = '\0';
        param0[0x4b9] = '\0';
        param0[0x4ba] = '\0';
        param0[0x4bb] = '\0';
        param0[0x4bc] = '\x04';
        param0[0x4bd] = '\0';
        param0[0x4be] = '\0';
        param0[0x4bf] = '\b';
        *(long **)(param0 + 0x20) = param_1;
        *(long *)(param0 + 0x4d0) = param_3;
        return param0;
      }
      pcVar11 = (char *)(long)iVar6;
      unregister_chrdev_region(*(undefined4 *)(param0 + 0x340),1);
      goto LAB_0010ca9c;
    }
    _raw_spin_unlock(&driver_lock);
  }
  pcVar11 = (char *)0xfffffffffffffff4;
LAB_0010ca9c:
  pcVar2 = "client";
  if ((*(uint *)(param_1 + 3) & 1) != 0) {
    pcVar2 = "privileged";
  }
  _printk(&DAT_00102854,"tee_device_alloc",pcVar2);
  if ((param0 != (char *)0x0) && (*(int *)(param0 + 0x28) < 0x20)) {
    _raw_spin_lock(&driver_lock);
    uVar8 = *(uint *)(param0 + 0x28);
    puVar1 = (ulong *)(&dev_mask + (ulong)(uVar8 >> 6) * 8);
    Hint_Prefetch(puVar1,2,0,1);
    do {
      cVar3 = '\x01';
      bVar4 = (bool)ExclusiveMonitorPass(puVar1,0x10);
      if (bVar4) {
        *puVar1 = *puVar1 & (1L << ((ulong)uVar8 & 0x3f) ^ 0xffffffffffffffffU);
        cVar3 = ExclusiveMonitorsStatus();
      }
    } while (cVar3 != '\0');
    _raw_spin_unlock(&driver_lock);
  }
  kfree(param0);
  return pcVar11;
}


/* ==== FUNC tee_release_device @ 0010cb68 size=136 ==== */

void tee_release_device(long param_1)

{
  ulong *puVar1;
  uint uVar2;
  char cVar3;
  bool bVar4;
  
  _raw_spin_lock(&driver_lock);
  uVar2 = *(uint *)(param_1 + -8);
  puVar1 = (ulong *)(&dev_mask + (ulong)(uVar2 >> 6) * 8);
  Hint_Prefetch(puVar1,2,0,1);
  do {
    cVar3 = '\x01';
    bVar4 = (bool)ExclusiveMonitorPass(puVar1,0x10);
    if (bVar4) {
      *puVar1 = *puVar1 & (1L << ((ulong)uVar2 & 0x3f) ^ 0xffffffffffffffffU);
      cVar3 = ExclusiveMonitorsStatus();
    }
  } while (cVar3 != '\0');
  _raw_spin_unlock(&driver_lock);
  idr_destroy(param_1 + 0x488);
  kfree(param_1 + -0x30);
  return;
}


/* ==== FUNC tee_device_register @ 0010cc04 size=160 ==== */

int tee_device_register(long param_1)

{
  int iVar1;
  
  if ((*(byte *)(param_1 + 0x2c) & 1) == 0) {
    *(undefined ***)(param_1 + 0x368) = &tee_dev_groups;
    iVar1 = cdev_device_add(param_1 + 0x3d8);
    if (iVar1 == 0) {
      *(uint *)(param_1 + 0x2c) = *(uint *)(param_1 + 0x2c) | 1;
    }
    else {
      _dev_err(param_1 + 0x30,"unable to cdev_device_add() %s, major %d, minor %d, err=%d\n",param_1
               ,*(uint *)(param_1 + 0x340) >> 0x14,*(uint *)(param_1 + 0x340) & 0xfffff,iVar1);
    }
  }
  else {
    _dev_err(param_1 + 0x30,"attempt to register twice\n");
    iVar1 = -0x16;
  }
  return iVar1;
}


/* ==== FUNC tee_device_unregister @ 0010cca8 size=140 ==== */

void tee_device_unregister(long param_1)

{
  long lVar1;
  code *pcVar2;
  
  if (param_1 != 0) {
    if ((*(byte *)(param_1 + 0x2c) & 1) != 0) {
      cdev_device_del(param_1 + 0x3d8,param_1 + 0x30);
    }
    mutex_lock(param_1 + 0x488);
    if (*(long *)(param_1 + 0x20) == 0) {
                    /* WARNING: Does not return */
      pcVar2 = (code *)SoftwareBreakpoint(0x800,0x10cd34);
      (*pcVar2)();
    }
    lVar1 = *(long *)(param_1 + 0x460) + -1;
    *(long *)(param_1 + 0x460) = lVar1;
    if (lVar1 == 0) {
      *(undefined8 *)(param_1 + 0x20) = 0;
      complete(param_1 + 0x468);
    }
    mutex_unlock(param_1 + 0x488);
    wait_for_completion(param_1 + 0x468);
    *(undefined8 *)(param_1 + 0x4d0) = 0;
    put_device(param_1 + 0x30);
  }
  return;
}


/* ==== FUNC tee_get_drvdata @ 0010cd3c size=8 ==== */

undefined8 tee_get_drvdata(long param_1)

{
  return *(undefined8 *)(param_1 + 200);
}


/* ==== FUNC tee_client_open_context @ 0010cd48 size=252 ==== */

ulong tee_client_open_context
                (long *param_1,undefined8 param_2,undefined8 param_3,undefined8 *param_4)

{
  long lVar1;
  ulong uVar2;
  long lVar3;
  undefined8 *local_60;
  undefined8 uStack_58;
  undefined8 local_50;
  undefined8 local_48;
  undefined4 local_40;
  long local_38;
  
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  local_60 = &local_48;
  if (param_4 != (undefined8 *)0x0) {
    local_60 = param_4;
  }
  if (param_1 == (long *)0x0) {
    lVar1 = 0;
  }
  else {
    lVar1 = *param_1 + 0x30;
  }
  local_40 = 0;
  local_48 = 0;
  lVar3 = 0;
  uStack_58 = param_3;
  local_50 = param_2;
  do {
    lVar1 = class_find_device(tee_class,lVar1,&local_60,match_dev);
    put_device(lVar3);
    if (lVar1 == 0) {
      uVar2 = 0xfffffffffffffffe;
      goto LAB_0010ce10;
    }
    uVar2 = teedev_open(lVar1 + -0x30);
  } while ((0xfffffffffffff000 < uVar2) && (lVar3 = lVar1, uVar2 != 0xfffffffffffffff4));
  put_device(lVar1);
  if (uVar2 < 0xfffffffffffff001) {
    *(undefined1 *)(uVar2 + 0x15) = 1;
  }
LAB_0010ce10:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar2;
}


/* ==== FUNC match_dev @ 0010ce48 size=120 ==== */

void match_dev(long param_1,undefined8 *param_2)

{
  code *pcVar1;
  
  pcVar1 = (code *)**(undefined8 **)(*(long *)(param_1 + -0x10) + 8);
  if (*(int *)(pcVar1 + -4) != -0x5bbce056) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10ce88);
    (*pcVar1)();
  }
  (*pcVar1)(param_1 + -0x30,*param_2);
  if (*(int *)((code *)param_2[2] + -4) != 0xb1b2943) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10ceac);
    (*pcVar1)();
  }
  (*(code *)param_2[2])(*param_2,param_2[1]);
  return;
}


/* ==== FUNC tee_client_close_context @ 0010cec4 size=28 ==== */

void tee_client_close_context(void)

{
  teedev_close_context();
  return;
}


/* ==== FUNC tee_client_get_version @ 0010cee4 size=68 ==== */

void tee_client_get_version(long *param_1)

{
  code *pcVar1;
  
  pcVar1 = (code *)**(undefined8 **)(*(long *)(*param_1 + 0x20) + 8);
  if (*(int *)(pcVar1 + -4) != -0x5bbce056) {
                    /* WARNING: Does not return */
    pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10cf18);
    (*pcVar1)();
  }
  (*pcVar1)();
  return;
}


/* ==== FUNC tee_client_open_session @ 0010cf2c size=80 ==== */

undefined8 tee_client_open_session(long *param_1)

{
  undefined8 uVar1;
  code *pcVar2;
  
  pcVar2 = *(code **)(*(long *)(*(long *)(*param_1 + 0x20) + 8) + 0x18);
  if (pcVar2 == (code *)0x0) {
    return 0xffffffea;
  }
  if (*(int *)(pcVar2 + -4) != 0x218f5abb) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x10cf64);
    (*pcVar2)();
  }
  uVar1 = (*pcVar2)();
  return uVar1;
}


/* ==== FUNC tee_client_close_session @ 0010cf80 size=80 ==== */

undefined8 tee_client_close_session(long *param_1)

{
  undefined8 uVar1;
  code *pcVar2;
  
  pcVar2 = *(code **)(*(long *)(*(long *)(*param_1 + 0x20) + 8) + 0x20);
  if (pcVar2 == (code *)0x0) {
    return 0xffffffea;
  }
  if (*(int *)(pcVar2 + -4) != 0x6264a057) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x10cfb8);
    (*pcVar2)();
  }
  uVar1 = (*pcVar2)();
  return uVar1;
}


/* ==== FUNC tee_client_invoke_func @ 0010cfd4 size=80 ==== */

undefined8 tee_client_invoke_func(long *param_1)

{
  undefined8 uVar1;
  code *pcVar2;
  
  pcVar2 = *(code **)(*(long *)(*(long *)(*param_1 + 0x20) + 8) + 0x28);
  if (pcVar2 == (code *)0x0) {
    return 0xffffffea;
  }
  if (*(int *)(pcVar2 + -4) != -0x3db0194c) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x10d00c);
    (*pcVar2)();
  }
  uVar1 = (*pcVar2)();
  return uVar1;
}


/* ==== FUNC tee_client_cancel_req @ 0010d028 size=88 ==== */

undefined8 tee_client_cancel_req(long *param_1,undefined4 *param_2)

{
  undefined8 uVar1;
  code *pcVar2;
  
  pcVar2 = *(code **)(*(long *)(*(long *)(*param_1 + 0x20) + 8) + 0x30);
  if (pcVar2 == (code *)0x0) {
    return 0xffffffea;
  }
  if (*(int *)(pcVar2 + -4) != -0x76cfd59f) {
                    /* WARNING: Does not return */
    pcVar2 = (code *)SoftwareBreakpoint(0x8229,0x10d068);
    (*pcVar2)();
  }
  uVar1 = (*pcVar2)(param_1,*param_2,param_2[1]);
  return uVar1;
}


/* ==== FUNC tee_client_device_match @ 0010d084 size=68 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 tee_client_device_match(long param_1,long param_2)

{
  long lVar1;
  long *plVar2;
  long *plVar3;
  
  plVar3 = *(long **)(param_2 + -8);
  do {
    if (*plVar3 == _uuid_null && plVar3[1] == _pin_user_pages_fast) {
      return 0;
    }
    lVar1 = *plVar3;
    plVar2 = plVar3 + 1;
    plVar3 = plVar3 + 2;
  } while (*(long *)(param_1 + -0x10) != lVar1 || *(long *)(param_1 + -8) != *plVar2);
  return 1;
}


/* ==== FUNC tee_client_device_uevent @ 0010d0cc size=48 ==== */

void tee_client_device_uevent(long param_1,undefined8 param_2)

{
  add_uevent_var(param_2,"MODALIAS=tee:%pUb",param_1 + -0x10);
  return;
}


/* ==== FUNC mitee_tee_init @ 0010d100 size=244 ==== */

ulong mitee_tee_init(void)

{
  uint uVar1;
  ulong uVar2;
  
  _printk(&DAT_0010180a,"mitee_tee_init");
  tee_class = class_create(&DAT_001032f8);
  if (tee_class < 0xfffffffffffff001) {
    uVar1 = alloc_chrdev_region(&tee_devt,0,0x20,&DAT_001032f8);
    if (uVar1 == 0) {
      uVar1 = bus_register(&tee_bus_type);
      if (uVar1 == 0) {
        return 0;
      }
      _printk(&DAT_00102884,"mitee_tee_init");
      unregister_chrdev_region(tee_devt,0x20);
    }
    else {
      _printk(&DAT_00101c97,"mitee_tee_init");
    }
    uVar2 = (ulong)uVar1;
    class_destroy(tee_class);
    tee_class = 0;
  }
  else {
    _printk(&DAT_0010129a,"mitee_tee_init");
    uVar2 = tee_class & 0xffffffff;
  }
  return uVar2;
}


/* ==== FUNC mitee_tee_exit @ 0010d1f8 size=76 ==== */

void mitee_tee_exit(void)

{
  bus_unregister(&tee_bus_type);
  unregister_chrdev_region(tee_devt,0x20);
  class_destroy(tee_class);
  tee_class = 0;
  return;
}


/* ==== FUNC tee_ioctl @ 0010d248 size=3476 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void tee_ioctl(long param_1,int param_2,undefined8 param_3)

{
  undefined4 uVar1;
  undefined8 *puVar2;
  undefined8 uVar3;
  int iVar4;
  long lVar5;
  long lVar6;
  ulong uVar7;
  undefined *puVar8;
  code *pcVar9;
  ulong uVar10;
  ulong uVar11;
  long *plVar12;
  ulong uVar13;
  ulong uVar14;
  ulong local_b8;
  ulong local_b0;
  undefined4 local_a4;
  undefined8 local_a0;
  undefined8 local_98;
  undefined8 local_90;
  undefined8 local_88;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  long local_68;
  
  lVar5 = sp_el0;
  local_68 = *(long *)(lVar5 + 0x620);
  plVar12 = *(long **)(param_1 + 0xd8);
  lVar5 = -0x16;
  if (param_2 < -0x7fef5bfe) {
    if (param_2 == -0x7ffb5bfb) {
      if (*(long *)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x20) == 0)
      goto switchD_0010d2bc_caseD_8010a404;
      local_a0 = local_a0 & 0xffffffff00000000;
      lVar5 = _copy_from_user(&local_a0,param_3,4);
      if (lVar5 == 0) {
        pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x20);
        if (*(int *)(pcVar9 + -4) != 0x6264a057) {
                    /* WARNING: Does not return */
          pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10d758);
          (*pcVar9)();
        }
        iVar4 = (*pcVar9)(plVar12,local_a0 & 0xffffffff);
LAB_0010d850:
        lVar5 = (long)iVar4;
        goto switchD_0010d2bc_caseD_8010a404;
      }
    }
    else {
      if (param_2 != -0x7ff75bfc) {
        if (param_2 == -0x7ff35c00) {
          local_98 = local_98 & 0xffffffff00000000;
          local_a0 = 0;
          pcVar9 = (code *)**(undefined8 **)(*(long *)(*plVar12 + 0x20) + 8);
          if (*(int *)(pcVar9 + -4) != -0x5bbce056) {
                    /* WARNING: Does not return */
            pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10d3dc);
            (*pcVar9)();
          }
          (*pcVar9)(*plVar12,&local_a0);
          if ((*(byte *)(*(long *)(*plVar12 + 0x20) + 0x18) & 1) != 0) {
            local_98 = local_98 | 2;
          }
          lVar6 = _copy_to_user(param_3,&local_a0,0xc);
          lVar5 = 0;
          if (lVar6 != 0) {
            lVar5 = -0xe;
          }
        }
        goto switchD_0010d2bc_caseD_8010a404;
      }
      if (*(long *)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x30) == 0)
      goto switchD_0010d2bc_caseD_8010a404;
      local_a0 = 0;
      lVar5 = _copy_from_user(&local_a0,param_3,8);
      if (lVar5 == 0) {
        pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x30);
        if (*(int *)(pcVar9 + -4) != -0x76cfd59f) {
                    /* WARNING: Does not return */
          pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10d84c);
          (*pcVar9)();
        }
        iVar4 = (*pcVar9)(plVar12,local_a0 & 0xffffffff,local_a0._4_4_);
        goto LAB_0010d850;
      }
    }
    goto LAB_0010d78c;
  }
  switch(param_2) {
  case -0x7fef5bfe:
    local_b8 = 0;
    local_b0 = 0;
    local_78 = 0;
    local_70 = 0;
    local_88 = 0;
    local_80 = 0;
    local_98 = 0;
    local_90 = 0;
    local_a0 = 0;
    if (*(long *)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x18) == 0) {
LAB_0010d810:
      lVar5 = -0x16;
      goto switchD_0010d2bc_caseD_8010a404;
    }
    lVar5 = _copy_from_user(&local_b8,param_3,0x10);
    uVar7 = local_b8;
    if (lVar5 != 0) {
LAB_0010d6a8:
      lVar5 = -0xe;
      goto switchD_0010d2bc_caseD_8010a404;
    }
    if (local_b0 - 0x401 < 0xfffffffffffffc37) goto LAB_0010d810;
    lVar5 = _copy_from_user(&local_a0,local_b8,0x38);
    if (lVar5 != 0) goto LAB_0010d6a8;
    uVar10 = (ulong)local_70._4_4_ * 0x20;
    if (uVar10 + 0x38 != local_b0) goto LAB_0010d810;
    if (local_70._4_4_ != 0) {
      lVar6 = __kmalloc(uVar10,0xdc0);
      if (lVar6 == 0) {
LAB_0010db70:
        lVar5 = -0xc;
        goto switchD_0010d2bc_caseD_8010a404;
      }
      lVar5 = uVar7 + 0x38;
      iVar4 = params_from_user(plVar12,lVar6,local_70._4_4_,lVar5);
      if (iVar4 == 0) goto LAB_0010dbd4;
LAB_0010dea8:
      uVar7 = (ulong)local_70._4_4_;
      if (local_70._4_4_ != 0) {
        uVar13 = 0;
        uVar11 = 0;
        uVar14 = uVar10;
        do {
          if ((uVar10 < uVar13) || (uVar14 < 8)) goto LAB_0010df90;
          if (*(byte *)(lVar6 + uVar13) - 5 < 3) {
            if ((uVar10 < uVar13 + 0x18) || (uVar14 - 0x18 < 8)) {
LAB_0010df90:
                    /* WARNING: Does not return */
              pcVar9 = (code *)SoftwareBreakpoint(1,0x10df94);
              (*pcVar9)();
            }
            if (*(long *)(lVar6 + uVar13 + 0x18) != 0) {
              tee_shm_put();
              uVar7 = local_70 >> 0x20;
            }
          }
          uVar11 = uVar11 + 1;
          uVar13 = uVar13 + 0x20;
          uVar14 = uVar14 - 0x20;
        } while (uVar11 < uVar7);
      }
      goto LAB_0010df24;
    }
    uVar10 = 0;
    lVar6 = 0;
    lVar5 = 0;
LAB_0010dbd4:
    if ((int)local_80 < -0x40000000) {
      iVar4 = -1;
    }
    else {
      pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x18);
      if (*(int *)(pcVar9 + -4) != 0x218f5abb) {
                    /* WARNING: Does not return */
        pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10dd84);
        (*pcVar9)();
      }
      iVar4 = (*pcVar9)(plVar12,&local_a0,lVar6);
      if (iVar4 == 0) {
        puVar2 = (undefined8 *)sp_el0;
        uVar11 = uVar7 + 0x28;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar13 = uVar11, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar13 = uVar11 & (long)(uVar11 * 0x100) >> 8;
        }
        if (uVar13 < 0x7ffffffffd) {
          uVar1 = (undefined4)local_78;
          uaccess_ttbr0_enable();
          *(undefined4 *)(uVar11 & 0xff7fffffffffffff) = uVar1;
          uaccess_ttbr0_disable();
          uVar11 = uVar7 + 0x2c;
          if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
             (uVar13 = uVar11, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
            uVar13 = uVar11 & (long)(uVar11 * 0x100) >> 8;
          }
          if (0x7ffffffffc < uVar13) goto LAB_0010de68;
          uVar1 = local_78._4_4_;
          uaccess_ttbr0_enable();
          *(undefined4 *)(uVar11 & 0xff7fffffffffffff) = uVar1;
          uaccess_ttbr0_disable();
          uVar7 = uVar7 + 0x30;
          if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
             (uVar11 = uVar7, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
            uVar11 = uVar7 & (long)(uVar7 * 0x100) >> 8;
          }
          if (0x7ffffffffc < uVar11) goto LAB_0010de68;
          uVar1 = (undefined4)local_70;
          uaccess_ttbr0_enable();
          *(undefined4 *)(uVar7 & 0xff7fffffffffffff) = uVar1;
          uaccess_ttbr0_disable();
          iVar4 = params_to_user(lVar5,local_70._4_4_,lVar6);
          if (iVar4 == 0) goto LAB_0010dea4;
        }
        else {
LAB_0010de68:
          iVar4 = -0xe;
        }
        pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x20);
        if (pcVar9 != (code *)0x0) {
          if (*(int *)(pcVar9 + -4) != 0x6264a057) {
                    /* WARNING: Does not return */
            pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10dea0);
            (*pcVar9)();
          }
          (*pcVar9)(plVar12,local_78 & 0xffffffff);
        }
      }
    }
LAB_0010dea4:
    if (lVar6 != 0) goto LAB_0010dea8;
    break;
  case -0x7fef5bfd:
    local_b8 = 0;
    local_b0 = 0;
    local_98 = 0;
    local_90 = 0;
    local_a0 = 0;
    if (*(long *)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x28) == 0) goto LAB_0010d810;
    lVar5 = _copy_from_user(&local_b8,param_3,0x10);
    uVar7 = local_b8;
    if (lVar5 != 0) goto LAB_0010d6a8;
    if (local_b0 - 0x401 < 0xfffffffffffffc17) goto LAB_0010d810;
    lVar5 = _copy_from_user(&local_a0,local_b8,0x18);
    if (lVar5 != 0) goto LAB_0010d6a8;
    if (((ulong)local_90._4_4_ << 5 | 0x18) != local_b0) goto LAB_0010d810;
    if (local_90._4_4_ == 0) {
      uVar10 = 0;
      lVar6 = 0;
      lVar5 = 0;
LAB_0010dbf8:
      pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x28);
      if (*(int *)(pcVar9 + -4) != -0x3db0194c) {
                    /* WARNING: Does not return */
        pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10dc2c);
        (*pcVar9)();
      }
      iVar4 = (*pcVar9)(plVar12,&local_a0,lVar6);
      if (iVar4 == 0) {
        puVar2 = (undefined8 *)sp_el0;
        uVar11 = uVar7 + 0xc;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar13 = uVar11, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar13 = uVar11 & (long)(uVar11 * 0x100) >> 8;
        }
        if (uVar13 < 0x7ffffffffd) {
          uVar1 = local_98._4_4_;
          uaccess_ttbr0_enable();
          *(undefined4 *)(uVar11 & 0xff7fffffffffffff) = uVar1;
          uaccess_ttbr0_disable();
          uVar7 = uVar7 + 0x10;
          if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
             (uVar11 = uVar7, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
            uVar11 = uVar7 & (long)(uVar7 * 0x100) >> 8;
          }
          if (uVar11 < 0x7ffffffffd) {
            uVar1 = (int)local_90;
            uaccess_ttbr0_enable();
            *(undefined4 *)(uVar7 & 0xff7fffffffffffff) = uVar1;
            uaccess_ttbr0_disable();
            iVar4 = params_to_user(lVar5,local_90._4_4_,lVar6);
            if (lVar6 != 0) goto LAB_0010dcd4;
            break;
          }
        }
        iVar4 = -0xe;
      }
      if (lVar6 == 0) break;
    }
    else {
      uVar10 = (ulong)local_90._4_4_ << 5;
      lVar6 = __kmalloc(uVar10,0xdc0);
      if (lVar6 == 0) goto LAB_0010db70;
      lVar5 = uVar7 + 0x18;
      iVar4 = params_from_user(plVar12,lVar6,local_90._4_4_,lVar5);
      if (iVar4 == 0) goto LAB_0010dbf8;
    }
LAB_0010dcd4:
    uVar7 = (ulong)local_90._4_4_;
    if (local_90._4_4_ != 0) {
      uVar13 = 0;
      uVar11 = 0;
      uVar14 = uVar10;
      do {
        if ((uVar10 < uVar13) || (uVar14 < 8)) goto LAB_0010df90;
        if (*(byte *)(lVar6 + uVar13) - 5 < 3) {
          if ((uVar10 < uVar13 + 0x18) || (uVar14 - 0x18 < 8)) goto LAB_0010df90;
          if (*(long *)(lVar6 + uVar13 + 0x18) != 0) {
            tee_shm_put();
            uVar7 = local_90 >> 0x20;
          }
        }
        uVar11 = uVar11 + 1;
        uVar13 = uVar13 + 0x20;
        uVar14 = uVar14 - 0x20;
      } while (uVar11 < uVar7);
    }
LAB_0010df24:
    kfree(lVar6);
    break;
  case -0x7fef5bfc:
  case -0x7fef5bfb:
    goto switchD_0010d2bc_caseD_8010a404;
  case -0x7fef5bfa:
    local_a0 = 0;
    local_98 = 0;
    if (*(long *)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x38) == 0)
    goto switchD_0010d2bc_caseD_8010a404;
    local_a4 = 0;
    lVar5 = _copy_from_user(&local_a0,param_3,0x10);
    uVar7 = local_a0;
    if (lVar5 == 0) {
      if (0xfffffffffffffc06 < local_98 - 0x401) {
        puVar2 = (undefined8 *)sp_el0;
        uVar10 = local_a0 + 4;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar11 = uVar10, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar11 = uVar10 & (long)(uVar10 * 0x100) >> 8;
        }
        if (0x7ffffffffc < uVar11) goto LAB_0010d78c;
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar11 = daif;
          daif = uVar11 | 0xc0;
          uVar11 = ttbr1_el1;
          ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar11 & 0xffffffffffff;
          ttbr0_el1 = puVar2[1];
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        uVar11 = (ulong)*(uint *)(uVar10 & 0xff7fffffffffffff);
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar13 = daif;
          daif = uVar13 | 0xc0;
          uVar13 = ttbr1_el1;
          ttbr0_el1 = (uVar13 & 0xffffffffffff) - 0x1000;
          ttbr1_el1 = uVar13 & 0xffffffffffff;
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        local_b8 = CONCAT44(local_b8._4_4_,*(uint *)(uVar10 & 0xff7fffffffffffff));
        if ((uVar11 << 5 | 8) == local_98) {
          lVar5 = __kmalloc(uVar11 << 5,0xdc0);
          if (lVar5 == 0) {
LAB_0010df34:
            lVar5 = -0xc;
            goto switchD_0010d2bc_caseD_8010a404;
          }
          iVar4 = params_from_user(plVar12,lVar5,uVar11,uVar7 + 8);
          if (iVar4 == 0) {
            pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x38);
            if (*(int *)(pcVar9 + -4) != -0x42821f99) {
                    /* WARNING: Does not return */
              pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10dacc);
              (*pcVar9)();
            }
            iVar4 = (*pcVar9)(plVar12,&local_a4,&local_b8,lVar5);
            uVar1 = local_a4;
            if (iVar4 == 0) {
              if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
                 (uVar11 = uVar7, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
                uVar11 = uVar7 & (long)(uVar7 << 8) >> 8;
              }
              if (uVar11 < 0x7ffffffffd) {
                uaccess_ttbr0_enable();
                *(undefined4 *)(uVar7 & 0xff7fffffffffffff) = uVar1;
                uaccess_ttbr0_disable();
                if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
                   (uVar11 = uVar10, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
                  uVar11 = uVar10 & (long)(uVar10 * 0x100) >> 8;
                }
                if (uVar11 < 0x7ffffffffd) {
                  uVar1 = (undefined4)local_b8;
                  uaccess_ttbr0_enable();
                  *(undefined4 *)(uVar10 & 0xff7fffffffffffff) = uVar1;
                  uaccess_ttbr0_disable();
                  iVar4 = params_to_supp(uVar7 + 8,local_b8 & 0xffffffff,lVar5);
                  goto LAB_0010db60;
                }
              }
              iVar4 = -0xe;
            }
          }
LAB_0010db60:
          kfree(lVar5);
          lVar5 = (long)iVar4;
          goto switchD_0010d2bc_caseD_8010a404;
        }
      }
LAB_0010d6f4:
      lVar5 = -0x16;
      goto switchD_0010d2bc_caseD_8010a404;
    }
    goto LAB_0010d78c;
  case -0x7fef5bf9:
    local_a0 = 0;
    local_98 = 0;
    if (*(long *)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x40) == 0)
    goto switchD_0010d2bc_caseD_8010a404;
    lVar5 = _copy_from_user(&local_a0,param_3,0x10);
    uVar7 = local_a0;
    if (lVar5 == 0) {
      if (local_98 - 0x401 < 0xfffffffffffffc07) goto LAB_0010d6f4;
      puVar2 = (undefined8 *)sp_el0;
      if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
         (uVar10 = local_a0, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
        uVar10 = local_a0 & (long)(local_a0 << 8) >> 8;
      }
      if (uVar10 < 0x7ffffffffd) {
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar10 = daif;
          daif = uVar10 | 0xc0;
          uVar10 = ttbr1_el1;
          ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar10 & 0xffffffffffff;
          ttbr0_el1 = puVar2[1];
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        uVar1 = *(undefined4 *)(local_a0 & 0xff7fffffffffffff);
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar10 = daif;
          daif = uVar10 | 0xc0;
          uVar10 = ttbr1_el1;
          ttbr0_el1 = (uVar10 & 0xffffffffffff) - 0x1000;
          ttbr1_el1 = uVar10 & 0xffffffffffff;
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        uVar10 = local_a0 + 4;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar11 = uVar10, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar11 = uVar10 & (long)(uVar10 * 0x100) >> 8;
        }
        if (uVar11 < 0x7ffffffffd) {
          if ((_system_cpucaps >> 0x26 & 1) == 0) {
            uVar3 = daif;
            uVar11 = daif;
            daif = uVar11 | 0xc0;
            uVar11 = ttbr1_el1;
            ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar11 & 0xffffffffffff;
            ttbr0_el1 = puVar2[1];
            InstructionSynchronizationBarrier();
            daif = uVar3;
          }
          uVar10 = (ulong)*(uint *)(uVar10 & 0xff7fffffffffffff);
          if ((_system_cpucaps >> 0x26 & 1) == 0) {
            uVar3 = daif;
            uVar11 = daif;
            daif = uVar11 | 0xc0;
            uVar11 = ttbr1_el1;
            ttbr0_el1 = (uVar11 & 0xffffffffffff) - 0x1000;
            ttbr1_el1 = uVar11 & 0xffffffffffff;
            InstructionSynchronizationBarrier();
            daif = uVar3;
          }
          if ((uVar10 << 5 | 8) <= local_98) {
            lVar5 = __kmalloc(uVar10 << 5,0xdc0);
            if (lVar5 != 0) {
              iVar4 = params_from_supp(lVar5,uVar10,uVar7 + 8);
              if (iVar4 == 0) {
                pcVar9 = *(code **)(*(long *)(*(long *)(*plVar12 + 0x20) + 8) + 0x40);
                if (*(int *)(pcVar9 + -4) != -0x1106102a) {
                    /* WARNING: Does not return */
                  pcVar9 = (code *)SoftwareBreakpoint(0x8228,0x10d65c);
                  (*pcVar9)();
                }
                iVar4 = (*pcVar9)(plVar12,uVar1,uVar10,lVar5);
              }
              kfree(lVar5);
              lVar5 = (long)iVar4;
              goto switchD_0010d2bc_caseD_8010a404;
            }
            goto LAB_0010df34;
          }
          goto LAB_0010d6f4;
        }
      }
    }
LAB_0010d78c:
    lVar5 = -0xe;
    goto switchD_0010d2bc_caseD_8010a404;
  default:
    if (param_2 == -0x3fef5bff) {
      local_a0 = 0;
      local_98 = 0;
      lVar5 = _copy_from_user(&local_a0,param_3,0x10);
      if (lVar5 == 0) {
        if ((int)local_98 == 0x6d656d) {
          lVar5 = vmalloc(local_a0);
          if (lVar5 == 0) {
            _printk(&DAT_0010144c,"tee_ioctl_shm_alloc");
            iVar4 = -0xc;
            goto LAB_0010d8f0;
          }
          uVar7 = tee_shm_register(plVar12,lVar5,local_a0,0x142);
          if (0xfffffffffffff000 < uVar7) {
            vfree(lVar5);
            puVar8 = &DAT_001036c1;
            goto LAB_0010dbb4;
          }
          *(long *)(uVar7 + 0x10) = lVar5;
        }
        else {
          uVar7 = tee_shm_alloc(plVar12,local_a0,3);
          if (0xfffffffffffff000 < uVar7) {
            puVar8 = &DAT_0010261a;
LAB_0010dbb4:
            _printk(puVar8,"tee_ioctl_shm_alloc");
LAB_0010dbc0:
            iVar4 = (int)uVar7;
            goto LAB_0010d8f0;
          }
        }
        local_98 = *(ulong *)(uVar7 + 0x3c);
        local_a0 = *(ulong *)(uVar7 + 0x18);
        lVar5 = _copy_to_user(param_3,&local_a0,0x10);
        if (lVar5 == 0) {
LAB_0010d8dc:
          iVar4 = tee_shm_get_fd(uVar7);
        }
        else {
LAB_0010d894:
          iVar4 = -0xe;
        }
        tee_shm_put(uVar7);
      }
      else {
LAB_0010d7ac:
        iVar4 = -0xe;
      }
    }
    else {
      if (param_2 != -0x3fe75bf7) goto switchD_0010d2bc_caseD_8010a404;
      local_98 = 0;
      local_90 = 0;
      local_a0 = 0;
      lVar5 = _copy_from_user(&local_a0,param_3,0x18);
      if (lVar5 != 0) goto LAB_0010d7ac;
      if ((int)local_90 == 0) {
        uVar7 = tee_shm_register(plVar12,local_a0,local_98,0x12);
        if (0xfffffffffffff000 < uVar7) goto LAB_0010dbc0;
        local_90 = *(ulong *)(uVar7 + 0x3c);
        local_98 = *(ulong *)(uVar7 + 0x18);
        lVar5 = _copy_to_user(param_3,&local_a0,0x18);
        if (lVar5 != 0) goto LAB_0010d894;
        goto LAB_0010d8dc;
      }
      iVar4 = -0x16;
    }
LAB_0010d8f0:
    lVar5 = (long)iVar4;
    goto switchD_0010d2bc_caseD_8010a404;
  }
  lVar5 = (long)iVar4;
switchD_0010d2bc_caseD_8010a404:
  lVar6 = sp_el0;
  if (*(long *)(lVar6 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(lVar5);
  }
  return;
}


/* ==== FUNC tee_open @ 0010e01c size=68 ==== */

ulong tee_open(long param_1,long param_2)

{
  ulong uVar1;
  
  uVar1 = teedev_open(*(long *)(param_1 + 0x290) + -0x3d8);
  if (uVar1 < 0xfffffffffffff001) {
    *(undefined1 *)(uVar1 + 0x15) = 0;
    *(ulong *)(param_2 + 0xd8) = uVar1;
    uVar1 = 0;
  }
  return uVar1;
}


/* ==== FUNC tee_release @ 0010e064 size=36 ==== */

undefined8 tee_release(undefined8 param_1,long param_2)

{
  teedev_close_context(*(undefined8 *)(param_2 + 0xd8));
  return 0;
}


/* THUNK uaccess_ttbr0_enable @ 0010e088 -> FUN_0010e0c4 */
/* ==== FUNC FUN_0010e0c4 @ 0010e0c4 size=16 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void FUN_0010e0c4(void)

{
  long lVar1;
  undefined8 uVar2;
  ulong uVar3;
  
  if ((_system_cpucaps >> 0x26 & 1) == 0) {
    lVar1 = sp_el0;
    uVar2 = daif;
    uVar3 = daif;
    daif = uVar3 | 0xc0;
    uVar3 = ttbr1_el1;
    ttbr1_el1 = *(ulong *)(lVar1 + 8) & 0xffff000000000000 | uVar3 & 0xffffffffffff;
    ttbr0_el1 = *(ulong *)(lVar1 + 8);
    InstructionSynchronizationBarrier();
    daif = uVar2;
  }
  return;
}


/* THUNK uaccess_ttbr0_disable @ 0010e0dc -> FUN_0010e10c */
/* ==== FUNC FUN_0010e10c @ 0010e10c size=16 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

void FUN_0010e10c(void)

{
  undefined8 uVar1;
  ulong uVar2;
  
  if ((_system_cpucaps >> 0x26 & 1) == 0) {
    uVar1 = daif;
    uVar2 = daif;
    daif = uVar2 | 0xc0;
    uVar2 = ttbr1_el1;
    ttbr0_el1 = (uVar2 & 0xffffffffffff) - 0x1000;
    ttbr1_el1 = uVar2 & 0xffffffffffff;
    InstructionSynchronizationBarrier();
    daif = uVar1;
  }
  return;
}


/* ==== FUNC _copy_from_user @ 0010e120 size=272 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

size_t _copy_from_user(long param_1,ulong param_2,size_t param_3)

{
  undefined8 uVar1;
  size_t __n;
  undefined8 *puVar2;
  ulong uVar3;
  
  puVar2 = (undefined8 *)sp_el0;
  if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
     (uVar3 = param_2, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
    uVar3 = param_2 & (long)(param_2 << 8) >> 8;
  }
  __n = param_3;
  if (uVar3 <= 0x8000000000 - param_3) {
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      puVar2 = (undefined8 *)puVar2[1];
      uVar3 = ttbr1_el1;
      ttbr1_el1 = (ulong)puVar2 & 0xffff000000000000 | uVar3 & 0xffffffffffff;
      ttbr0_el1 = puVar2;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
    __n = __arch_copy_from_user(puVar2,param_1,param_2 & 0xff7fffffffffffff,param_3);
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      uVar3 = ttbr1_el1;
      ttbr0_el1 = (uVar3 & 0xffffffffffff) - 0x1000;
      ttbr1_el1 = uVar3 & 0xffffffffffff;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
  }
  if (__n != 0) {
    memset((void *)(param_1 + (param_3 - __n)),0,__n);
  }
  return __n;
}


/* ==== FUNC _copy_from_user @ 0010e244 size=272 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

size_t _copy_from_user(long param_1,ulong param_2,size_t param_3)

{
  undefined8 uVar1;
  size_t __n;
  undefined8 *puVar2;
  ulong uVar3;
  
  puVar2 = (undefined8 *)sp_el0;
  if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
     (uVar3 = param_2, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
    uVar3 = param_2 & (long)(param_2 << 8) >> 8;
  }
  __n = param_3;
  if (uVar3 <= 0x8000000000 - param_3) {
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      puVar2 = (undefined8 *)puVar2[1];
      uVar3 = ttbr1_el1;
      ttbr1_el1 = (ulong)puVar2 & 0xffff000000000000 | uVar3 & 0xffffffffffff;
      ttbr0_el1 = puVar2;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
    __n = __arch_copy_from_user(puVar2,param_1,param_2 & 0xff7fffffffffffff,param_3);
    if ((_system_cpucaps >> 0x26 & 1) == 0) {
      uVar1 = daif;
      uVar3 = daif;
      daif = uVar3 | 0xc0;
      uVar3 = ttbr1_el1;
      ttbr0_el1 = (uVar3 & 0xffffffffffff) - 0x1000;
      ttbr1_el1 = uVar3 & 0xffffffffffff;
      InstructionSynchronizationBarrier();
      daif = uVar1;
    }
  }
  if (__n != 0) {
    memset((void *)(param_1 + (param_3 - __n)),0,__n);
  }
  return __n;
}


/* ==== FUNC params_from_user @ 0010e368 size=360 ==== */

void params_from_user(long param_1,long param_2,long param_3,long param_4)

{
  uint uVar1;
  long lVar2;
  ulong uVar3;
  ulong *puVar4;
  ulong local_78;
  ulong local_70;
  ulong local_68;
  ulong local_60;
  long local_58;
  
  lVar2 = sp_el0;
  local_58 = *(long *)(lVar2 + 0x620);
  if (param_3 != 0) {
    puVar4 = (ulong *)(param_2 + 0x10);
    do {
      local_68 = 0;
      local_60 = 0;
      local_78 = 0;
      local_70 = 0;
      lVar2 = _copy_from_user(&local_78,param_4,0x20);
      if (lVar2 != 0) {
        uVar3 = 0xfffffff2;
        goto LAB_0010e498;
      }
      if (0x1ff < local_78) goto LAB_0010e484;
      uVar3 = 0xffffffea;
      puVar4[-2] = local_78;
      if (7 < ((uint)local_78 & 0xff)) goto LAB_0010e498;
      uVar1 = 1 << (ulong)((uint)local_78 & 0x1f);
      if ((uVar1 & 0xe0) != 0) {
        if (local_60 == 0xffffffffffffffff) {
          if (*(char *)(param_1 + 0x16) != '\0') {
            uVar3 = 0;
            goto LAB_0010e3c8;
          }
        }
        else {
          uVar3 = tee_shm_get_from_id(param_1);
          if (0xfffffffffffff000 < uVar3) goto LAB_0010e498;
          if ((!CARRY8(local_68,local_70)) && (local_68 + local_70 <= *(ulong *)(uVar3 + 0x18))) {
LAB_0010e3c8:
            puVar4[-1] = local_70;
            *puVar4 = local_68;
            puVar4[1] = uVar3;
            goto LAB_0010e3d0;
          }
          tee_shm_put();
        }
LAB_0010e484:
        uVar3 = 0xffffffea;
        goto LAB_0010e498;
      }
      if ((uVar1 & 5) == 0) {
        if ((uVar1 & 10) == 0) goto LAB_0010e498;
        puVar4[1] = local_60;
        puVar4[-1] = local_70;
        *puVar4 = local_68;
      }
LAB_0010e3d0:
      param_3 = param_3 + -1;
      puVar4 = puVar4 + 4;
      param_4 = param_4 + 0x20;
    } while (param_3 != 0);
  }
  uVar3 = 0;
LAB_0010e498:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar3);
  }
  return;
}


/* ==== FUNC params_to_user @ 0010e4d0 size=816 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 params_to_user(long param_1,long param_2,long param_3)

{
  ulong uVar1;
  undefined8 *puVar2;
  undefined8 uVar3;
  long lVar4;
  long lVar5;
  long lVar6;
  ulong uVar7;
  
  if (param_2 != 0) {
    lVar4 = 0;
    param_3 = param_3 + 0x18;
    lVar5 = param_1 * 0x100 + 0x1000;
    puVar2 = (undefined8 *)sp_el0;
    do {
      lVar6 = *(long *)(param_3 + lVar4 + -0x18);
      if (lVar6 - 6U < 2) {
        uVar1 = param_1 + lVar4 + 0x10;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar7 = uVar1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar7 = uVar1 & lVar5 >> 8;
        }
        if (0x7ffffffff8 < uVar7) {
          return 0xfffffff2;
        }
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar7 = daif;
          daif = uVar7 | 0xc0;
          uVar7 = ttbr1_el1;
          ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar7 & 0xffffffffffff;
          ttbr0_el1 = puVar2[1];
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        *(undefined8 *)(uVar1 & 0xff7fffffffffffff) = *(undefined8 *)(param_3 + lVar4 + -8);
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar1 = daif;
          daif = uVar1 | 0xc0;
          uVar1 = ttbr1_el1;
          ttbr0_el1 = (uVar1 & 0xffffffffffff) - 0x1000;
          ttbr1_el1 = uVar1 & 0xffffffffffff;
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
      }
      else if (lVar6 - 2U < 2) {
        uVar1 = param_1 + lVar4 + 8;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar7 = uVar1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar7 = uVar1 & lVar5 + -0x800 >> 8;
        }
        if (0x7ffffffff8 < uVar7) {
          return 0xfffffff2;
        }
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar7 = daif;
          daif = uVar7 | 0xc0;
          uVar7 = ttbr1_el1;
          ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar7 & 0xffffffffffff;
          ttbr0_el1 = puVar2[1];
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        *(undefined8 *)(uVar1 & 0xff7fffffffffffff) = *(undefined8 *)(param_3 + lVar4 + -0x10);
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar1 = daif;
          daif = uVar1 | 0xc0;
          uVar1 = ttbr1_el1;
          ttbr0_el1 = (uVar1 & 0xffffffffffff) - 0x1000;
          ttbr1_el1 = uVar1 & 0xffffffffffff;
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        uVar1 = param_1 + lVar4 + 0x10;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar7 = uVar1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar7 = uVar1 & lVar5 >> 8;
        }
        if (0x7ffffffff8 < uVar7) {
          return 0xfffffff2;
        }
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar7 = daif;
          daif = uVar7 | 0xc0;
          uVar7 = ttbr1_el1;
          ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar7 & 0xffffffffffff;
          ttbr0_el1 = puVar2[1];
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        *(undefined8 *)(uVar1 & 0xff7fffffffffffff) = *(undefined8 *)(param_3 + lVar4 + -8);
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar1 = daif;
          daif = uVar1 | 0xc0;
          uVar1 = ttbr1_el1;
          ttbr0_el1 = (uVar1 & 0xffffffffffff) - 0x1000;
          ttbr1_el1 = uVar1 & 0xffffffffffff;
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        uVar1 = param_1 + lVar4 + 0x18;
        if (((*(byte *)((long)puVar2 + 0x46) >> 5 & 1) != 0) ||
           (uVar7 = uVar1, ((uint)*puVar2 >> 0x1a & 1) != 0)) {
          uVar7 = uVar1 & lVar5 + 0x800 >> 8;
        }
        if (0x7ffffffff8 < uVar7) {
          return 0xfffffff2;
        }
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar7 = daif;
          daif = uVar7 | 0xc0;
          uVar7 = ttbr1_el1;
          ttbr1_el1 = puVar2[1] & 0xffff000000000000 | uVar7 & 0xffffffffffff;
          ttbr0_el1 = puVar2[1];
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
        *(undefined8 *)(uVar1 & 0xff7fffffffffffff) = *(undefined8 *)(param_3 + lVar4);
        if ((_system_cpucaps >> 0x26 & 1) == 0) {
          uVar3 = daif;
          uVar1 = daif;
          daif = uVar1 | 0xc0;
          uVar1 = ttbr1_el1;
          ttbr0_el1 = (uVar1 & 0xffffffffffff) - 0x1000;
          ttbr1_el1 = uVar1 & 0xffffffffffff;
          InstructionSynchronizationBarrier();
          daif = uVar3;
        }
      }
      param_2 = param_2 + -1;
      lVar5 = lVar5 + 0x2000;
      lVar4 = lVar4 + 0x20;
    } while (param_2 != 0);
  }
  return 0;
}


/* ==== FUNC params_to_supp @ 0010e850 size=284 ==== */

void params_to_supp(long param_1,long param_2,long param_3)

{
  uint uVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 *puVar4;
  undefined8 local_68;
  undefined8 local_60;
  undefined8 local_58;
  long local_50;
  long local_48;
  
  lVar2 = sp_el0;
  local_48 = *(long *)(lVar2 + 0x620);
  if (param_2 != 0) {
    puVar4 = (undefined8 *)(param_3 + 0x10);
    do {
      local_68 = puVar4[-2];
      local_60 = 0;
      uVar1 = (uint)local_68 & 0xff;
      if (uVar1 - 5 < 3) {
        local_58 = *puVar4;
        if (puVar4[1] == 0) {
          local_50 = -1;
        }
        else {
          local_60 = puVar4[-1];
          local_50 = (long)*(int *)(puVar4[1] + 0x40);
        }
      }
      else if ((uVar1 == 3) || (uVar1 == 1)) {
        local_60 = puVar4[-1];
        local_58 = *puVar4;
        local_50 = puVar4[1];
      }
      else {
        local_58 = 0;
        local_50 = 0;
        local_60 = 0;
      }
      lVar2 = _copy_to_user(param_1,&local_68,0x20);
      if (lVar2 != 0) {
        uVar3 = 0xfffffff2;
        goto LAB_0010e938;
      }
      param_2 = param_2 + -1;
      param_1 = param_1 + 0x20;
      puVar4 = puVar4 + 4;
    } while (param_2 != 0);
  }
  uVar3 = 0;
LAB_0010e938:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar3);
  }
  return;
}


/* ==== FUNC params_from_supp @ 0010e96c size=256 ==== */

void params_from_supp(long param_1,long param_2,long param_3)

{
  uint uVar1;
  long lVar2;
  undefined8 uVar3;
  undefined8 *puVar4;
  ulong local_58;
  undefined8 local_50;
  undefined8 local_48;
  undefined8 local_40;
  long local_38;
  
  lVar2 = sp_el0;
  local_38 = *(long *)(lVar2 + 0x620);
  if (param_2 != 0) {
    puVar4 = (undefined8 *)(param_1 + 0x10);
    do {
      local_48 = 0;
      local_40 = 0;
      local_58 = 0;
      local_50 = 0;
      lVar2 = _copy_from_user(&local_58,param_3,0x20);
      if (lVar2 != 0) {
        uVar3 = 0xfffffff2;
        goto LAB_0010ea3c;
      }
      if (0x1ff < local_58) {
        uVar3 = 0xffffffea;
        goto LAB_0010ea3c;
      }
      uVar1 = (uint)local_58 & 0xff;
      puVar4[-2] = local_58;
      if (uVar1 - 6 < 2) {
        puVar4[1] = 0;
        puVar4[-1] = 0;
        *puVar4 = local_48;
      }
      else if (uVar1 - 2 < 2) {
        puVar4[1] = local_40;
        puVar4[-1] = local_50;
        *puVar4 = local_48;
      }
      else {
        *puVar4 = 0;
        puVar4[1] = 0;
        puVar4[-1] = 0;
      }
      param_2 = param_2 + -1;
      puVar4 = puVar4 + 4;
      param_3 = param_3 + 0x20;
    } while (param_2 != 0);
  }
  uVar3 = 0;
LAB_0010ea3c:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar3);
  }
  return;
}


/* ==== FUNC implementation_id_show @ 0010ea70 size=164 ==== */

long implementation_id_show(long param_1,undefined8 param_2,undefined8 param_3)

{
  long lVar1;
  int iVar2;
  code *pcVar3;
  ulong local_38;
  undefined4 local_30;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_30 = 0;
  local_38 = 0;
  pcVar3 = (code *)**(undefined8 **)(*(long *)(param_1 + -0x10) + 8);
  if (*(int *)(pcVar3 + -4) != -0x5bbce056) {
                    /* WARNING: Does not return */
    pcVar3 = (code *)SoftwareBreakpoint(0x8228,0x10eac8);
    (*pcVar3)();
  }
  (*pcVar3)(param_1 + -0x30,&local_38);
  iVar2 = scnprintf(param_3,0x1000,&DAT_00101a1c,local_38 & 0xffffffff);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return (long)iVar2;
}


/* ==== FUNC tee_shm_alloc @ 0010eb18 size=448 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 * tee_shm_alloc(long *param_1,undefined8 param_2,uint param_3)

{
  code *pcVar1;
  int iVar2;
  undefined4 uVar3;
  ulong uVar4;
  undefined8 *puVar5;
  long lVar6;
  undefined8 *puVar7;
  long *plVar8;
  
  lVar6 = *param_1;
  if ((param_3 & 1) == 0) {
    _dev_err(*(undefined8 *)(lVar6 + 0x90),"only mapped allocations supported\n");
    return (undefined8 *)0xffffffffffffffea;
  }
  if ((param_3 & 0xffffff7c) != 0) {
    _dev_err(*(undefined8 *)(lVar6 + 0x90),"invalid shm flags 0x%x",param_3);
    return (undefined8 *)0xffffffffffffffea;
  }
  uVar4 = tee_device_get(lVar6);
  if ((uVar4 & 1) == 0) {
    return (undefined8 *)0xffffffffffffffea;
  }
  if (*(long *)(lVar6 + 0x4d0) == 0) {
    puVar7 = (undefined8 *)0xffffffffffffffea;
  }
  else {
    puVar5 = (undefined8 *)kmalloc_trace(_memstart_addr,0xdc0,0x50);
    if (puVar5 == (undefined8 *)0x0) {
      puVar7 = (undefined8 *)0xfffffffffffffff4;
    }
    else {
      *(undefined4 *)(puVar5 + 7) = 1;
      *(uint *)((long)puVar5 + 0x3c) = param_3 | 0x20;
      *puVar5 = param_1;
      plVar8 = *(long **)(*(long *)(lVar6 + 0x4d0) + ((ulong)(param_3 << 2) & 8));
      if (*(int *)(*(code **)*plVar8 + -4) != 0x731e6562) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10ebd4);
        (*pcVar1)();
      }
      iVar2 = (**(code **)*plVar8)(plVar8,puVar5,param_2);
      if (iVar2 == 0) {
        if ((param_3 >> 1 & 1) == 0) {
LAB_0010ec68:
          teedev_ctx_get(param_1);
          return puVar5;
        }
        mutex_lock(lVar6 + 0x488);
        uVar3 = idr_alloc(lVar6 + 0x4b8,puVar5,1,0,0xcc0);
        *(undefined4 *)(puVar5 + 8) = uVar3;
        mutex_unlock(lVar6 + 0x488);
        iVar2 = *(int *)(puVar5 + 8);
        if (-1 < iVar2) goto LAB_0010ec68;
        if (*(int *)(*(code **)(*plVar8 + 8) + -4) != 0x785b653c) {
                    /* WARNING: Does not return */
          pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10ecd0);
          (*pcVar1)();
        }
        (**(code **)(*plVar8 + 8))(plVar8,puVar5);
      }
      puVar7 = (undefined8 *)(long)iVar2;
      kfree(puVar5);
    }
  }
  tee_device_put(lVar6);
  return puVar7;
}


/* ==== FUNC tee_shm_alloc_kernel_buf @ 0010ecdc size=32 ==== */

void tee_shm_alloc_kernel_buf(undefined8 param_1,undefined8 param_2)

{
  tee_shm_alloc(param_1,param_2,1);
  return;
}


/* ==== FUNC tee_shm_register @ 0010ed00 size=1000 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 * tee_shm_register(long *param_1,ulong param_2,long param_3,uint param_4)

{
  int *piVar1;
  int iVar2;
  char cVar3;
  code *pcVar4;
  bool bVar5;
  undefined4 uVar6;
  int iVar7;
  ulong uVar8;
  undefined8 *puVar9;
  long *plVar10;
  long lVar11;
  long lVar12;
  long lVar13;
  long lVar14;
  ulong uVar15;
  ulong uVar16;
  undefined8 *puVar17;
  ulong uVar18;
  
  lVar14 = *param_1;
  if (((param_4 != 0x12) && (param_4 != 0x42)) && (param_4 != 0x142)) {
    _printk(&DAT_00102e57,"tee_shm_register",param_4);
    return (undefined8 *)0xfffffffffffffdf4;
  }
  uVar8 = tee_device_get(lVar14);
  if ((uVar8 & 1) == 0) {
    return (undefined8 *)0xffffffffffffffea;
  }
  lVar12 = *(long *)(*(long *)(lVar14 + 0x20) + 8);
  if ((*(long *)(lVar12 + 0x48) == 0) || (*(long *)(lVar12 + 0x50) == 0)) {
    tee_device_put(lVar14);
    return (undefined8 *)0xfffffffffffffdf4;
  }
  teedev_ctx_get(param_1);
  puVar9 = (undefined8 *)kmalloc_trace(_memstart_addr,0xdc0,0x50);
  if (puVar9 == (undefined8 *)0x0) {
    puVar17 = (undefined8 *)0xfffffffffffffff4;
    goto LAB_0010f078;
  }
  *(undefined4 *)(puVar9 + 7) = 1;
  param_2 = param_2 & (long)(param_2 << 8) >> 8;
  puVar9[3] = param_3;
  *puVar9 = param_1;
  uVar15 = param_2 & 0xfffffffffffff000;
  *(uint *)(puVar9 + 4) = (uint)param_2 & 0xfff;
  uVar8 = ((param_3 + param_2) - uVar15) + 0xfff;
  uVar16 = uVar8 >> 0xc;
  *(uint *)((long)puVar9 + 0x3c) = param_4 | 8;
  *(undefined4 *)(puVar9 + 8) = 0xffffffff;
  if ((uVar16 & 0xffffffff) >> 0x1f == 0) {
    uVar18 = -(uVar8 >> 0x2b & 1) & 0xfffffff800000000 | (uVar16 & 0xffffffff) << 3;
    plVar10 = (long *)__kmalloc(uVar18,0xdc0);
    puVar9[5] = plVar10;
    if (plVar10 == (long *)0x0) goto LAB_0010f044;
    if ((param_4 >> 4 & 1) == 0) {
      lVar12 = (long)(uVar8 * 0x100000) >> 0x20;
      uVar8 = is_vmalloc_addr(uVar15);
      if ((uVar8 & 1) == 0) {
        uVar8 = uVar16 & 0xffffffff;
        if (uVar16 << 0x20 != 0) {
          uVar18 = uVar18 >> 3;
          lVar11 = (((long)(uVar15 << 8) >> 8) + 0x8000000000U >> 6) - 0x200000000;
          lVar12 = -lVar12;
          if (0xfffffffffffffff < uVar18) {
            uVar18 = 0x1000000000000000;
          }
          do {
            if (uVar18 == 0) goto LAB_0010ee98;
            *plVar10 = lVar11;
            lVar13 = lVar11;
            if ((*(ulong *)(lVar11 + 8) & 1) != 0) {
              lVar13 = *(ulong *)(lVar11 + 8) - 1;
            }
            piVar1 = (int *)(lVar13 + 0x34);
            Hint_Prefetch(piVar1,2,0,1);
            do {
              cVar3 = '\x01';
              bVar5 = (bool)ExclusiveMonitorPass(piVar1,0x10);
              if (bVar5) {
                *piVar1 = *piVar1 + 1;
                cVar3 = ExclusiveMonitorsStatus();
              }
            } while (cVar3 != '\0');
            bVar5 = lVar12 != -1;
            lVar12 = lVar12 + 1;
            uVar18 = uVar18 - 1;
            lVar11 = lVar11 + 0x40;
            plVar10 = plVar10 + 1;
          } while (bVar5);
          goto LAB_0010ef88;
        }
      }
      else {
        uVar8 = uVar16 & 0xffffffff;
        if (uVar16 << 0x20 != 0) {
          uVar18 = uVar18 >> 3;
          lVar12 = -lVar12;
          if (0xfffffffffffffff < uVar18) {
            uVar18 = 0x1000000000000000;
          }
          uVar8 = uVar15;
          do {
            lVar11 = vmalloc_to_page(uVar8);
            if (lVar11 == 0) {
              _printk(&DAT_0010263a,"shm_get_kernel_pages");
              iVar7 = -0xc;
              if ((int)uVar16 != -0xc) goto LAB_0010f0d8;
              goto LAB_0010efa4;
            }
            lVar13 = lVar11;
            if ((*(ulong *)(lVar11 + 8) & 1) != 0) {
              lVar13 = *(ulong *)(lVar11 + 8) - 1;
            }
            piVar1 = (int *)(lVar13 + 0x34);
            Hint_Prefetch(piVar1,2,0,1);
            do {
              cVar3 = '\x01';
              bVar5 = (bool)ExclusiveMonitorPass(piVar1,0x10);
              if (bVar5) {
                *piVar1 = *piVar1 + 1;
                cVar3 = ExclusiveMonitorsStatus();
              }
            } while (cVar3 != '\0');
            if (uVar18 == 0) {
LAB_0010ee98:
                    /* WARNING: Does not return */
              pcVar4 = (code *)SoftwareBreakpoint(1,0x10ee9c);
              (*pcVar4)();
            }
            bVar5 = lVar12 != -1;
            lVar12 = lVar12 + 1;
            uVar18 = uVar18 - 1;
            uVar8 = uVar8 + 0x1000;
            *plVar10 = lVar11;
            plVar10 = plVar10 + 1;
          } while (bVar5);
LAB_0010ef88:
          uVar8 = uVar16 & 0xffffffff;
        }
      }
    }
    else {
      uVar8 = pin_user_pages_fast(uVar15,uVar16 & 0xffffffff,1,plVar10);
    }
    iVar7 = (int)uVar8;
    if (0 < iVar7) {
      puVar9[6] = uVar8 & 0xffffffff;
    }
    if (iVar7 != (int)uVar16) {
LAB_0010f0d8:
      iVar2 = -0xc;
      if (iVar7 < 0) {
        iVar2 = iVar7;
      }
      puVar17 = (undefined8 *)(long)iVar2;
      iVar7 = *(int *)(puVar9 + 8);
      goto joined_r0x0010f0ec;
    }
LAB_0010efa4:
    if (puVar9[6] == 0) {
      _printk(&DAT_0010305e,"tee_shm_register");
      goto LAB_0010f044;
    }
    mutex_lock(lVar14 + 0x488);
    uVar6 = idr_alloc(lVar14 + 0x4b8,puVar9,1,0,0xcc0);
    *(undefined4 *)(puVar9 + 8) = uVar6;
    mutex_unlock(lVar14 + 0x488);
    puVar17 = (undefined8 *)(long)*(int *)(puVar9 + 8);
    if (-1 < *(int *)(puVar9 + 8)) {
      pcVar4 = *(code **)(*(long *)(*(long *)(lVar14 + 0x20) + 8) + 0x48);
      if (*(int *)(pcVar4 + -4) != 0x50840db3) {
                    /* WARNING: Does not return */
        pcVar4 = (code *)SoftwareBreakpoint(0x8228,0x10f018);
        (*pcVar4)();
      }
      iVar7 = (*pcVar4)(param_1,puVar9,puVar9[5],puVar9[6],uVar15);
      if (iVar7 == 0) {
        return puVar9;
      }
      puVar17 = (undefined8 *)(long)iVar7;
      iVar7 = *(int *)(puVar9 + 8);
      goto joined_r0x0010f0ec;
    }
  }
  else {
    puVar9[5] = 0;
LAB_0010f044:
    puVar17 = (undefined8 *)0xfffffffffffffff4;
    iVar7 = *(int *)(puVar9 + 8);
joined_r0x0010f0ec:
    if (-1 < iVar7) {
      mutex_lock(lVar14 + 0x488);
      idr_remove(lVar14 + 0x4b8,(long)*(int *)(puVar9 + 8));
      mutex_unlock(lVar14 + 0x488);
    }
  }
  release_registered_pages(puVar9);
LAB_0010f078:
  kfree(puVar9);
  teedev_ctx_put(param_1);
  tee_device_put(lVar14);
  return puVar17;
}


/* ==== FUNC release_registered_pages @ 0010f104 size=200 ==== */

void release_registered_pages(long param_1)

{
  int *piVar1;
  int iVar2;
  char cVar3;
  bool bVar4;
  long lVar5;
  ulong uVar6;
  
  if (*(long *)(param_1 + 0x28) != 0) {
    if ((*(byte *)(param_1 + 0x3c) >> 4 & 1) == 0) {
      if (*(long *)(param_1 + 0x30) != 0) {
        uVar6 = 0;
        do {
          lVar5 = *(long *)(*(long *)(param_1 + 0x28) + uVar6 * 8);
          if ((*(ulong *)(lVar5 + 8) & 1) != 0) {
            lVar5 = *(ulong *)(lVar5 + 8) - 1;
          }
          piVar1 = (int *)(lVar5 + 0x34);
          Hint_Prefetch(piVar1,2,0,1);
          do {
            iVar2 = *piVar1;
            cVar3 = '\x01';
            bVar4 = (bool)ExclusiveMonitorPass(piVar1,0x10);
            if (bVar4) {
              *piVar1 = iVar2 + -1;
              cVar3 = ExclusiveMonitorsStatus();
            }
          } while (cVar3 != '\0');
          DataMemoryBarrier(2,3);
          if (iVar2 + -1 == 0) {
            __folio_put();
          }
          uVar6 = uVar6 + 1;
        } while (uVar6 < *(ulong *)(param_1 + 0x30));
      }
    }
    else {
      unpin_user_pages();
    }
    kfree(*(undefined8 *)(param_1 + 0x28));
  }
  return;
}


/* ==== FUNC tee_shm_get_fd @ 0010f1fc size=164 ==== */

int tee_shm_get_fd(long param_1)

{
  uint *puVar1;
  uint uVar2;
  char cVar3;
  bool bVar4;
  int iVar5;
  undefined8 uVar6;
  
  if ((*(byte *)(param_1 + 0x3c) >> 1 & 1) == 0) {
    return -0x16;
  }
  puVar1 = (uint *)(param_1 + 0x38);
  Hint_Prefetch(puVar1,2,0,1);
  do {
    uVar2 = *puVar1;
    cVar3 = '\x01';
    bVar4 = (bool)ExclusiveMonitorPass(puVar1,0x10);
    if (bVar4) {
      *puVar1 = uVar2 + 1;
      cVar3 = ExclusiveMonitorsStatus();
    }
  } while (cVar3 != '\0');
  if (uVar2 == 0) {
    uVar6 = 2;
  }
  else {
    if (-1 < (int)(uVar2 + 1 | uVar2)) goto LAB_0010f240;
    uVar6 = 1;
  }
  refcount_warn_saturate(puVar1,uVar6);
LAB_0010f240:
  iVar5 = anon_inode_getfd("tee_shm",&tee_shm_fops,param_1,2);
  if (iVar5 < 0) {
    tee_shm_put(param_1);
  }
  return iVar5;
}


/* ==== FUNC tee_shm_put @ 0010f2b0 size=372 ==== */

void tee_shm_put(undefined8 *param_1)

{
  long lVar1;
  uint uVar2;
  char cVar3;
  bool bVar4;
  int iVar5;
  long *plVar6;
  code *pcVar7;
  long lVar8;
  int *piVar9;
  
  piVar9 = (int *)(param_1 + 7);
  lVar8 = *(long *)*param_1;
  lVar1 = lVar8 + 0x488;
  mutex_lock(lVar1);
  Hint_Prefetch(piVar9,2,0,1);
  do {
    iVar5 = *piVar9;
    cVar3 = '\x01';
    bVar4 = (bool)ExclusiveMonitorPass(piVar9,0x10);
    if (bVar4) {
      *piVar9 = iVar5 + -1;
      cVar3 = ExclusiveMonitorsStatus();
    }
  } while (cVar3 != '\0');
  if (iVar5 == 1) {
    DataMemoryBarrier(2,1);
    if ((*(byte *)((long)param_1 + 0x3c) >> 1 & 1) != 0) {
      idr_remove(lVar8 + 0x4b8,(long)*(int *)(param_1 + 8));
    }
    mutex_unlock(lVar1);
    uVar2 = *(uint *)((long)param_1 + 0x3c);
    if ((uVar2 >> 5 & 1) == 0) {
      if ((uVar2 >> 3 & 1) != 0) {
        pcVar7 = *(code **)(*(long *)(*(long *)(lVar8 + 0x20) + 8) + 0x50);
        if (*(int *)(pcVar7 + -4) != -0x56583a09) {
                    /* WARNING: Does not return */
          pcVar7 = (code *)SoftwareBreakpoint(0x8228,0x10f34c);
          (*pcVar7)();
        }
        iVar5 = (*pcVar7)(*param_1,param_1);
        if (iVar5 != 0) {
          _dev_err(*(undefined8 *)(lVar8 + 0x90),"unregister shm %p failed: %d",param_1,iVar5);
        }
        release_registered_pages(param_1);
        if ((*(byte *)((long)param_1 + 0x3d) & 1) != 0) {
          vfree(param_1[2]);
        }
      }
    }
    else {
      plVar6 = *(long **)(*(long *)(lVar8 + 0x4d0) + ((ulong)(uVar2 << 2) & 8));
      pcVar7 = *(code **)(*plVar6 + 8);
      if (*(int *)(pcVar7 + -4) != 0x785b653c) {
                    /* WARNING: Does not return */
        pcVar7 = (code *)SoftwareBreakpoint(0x8228,0x10f3a4);
        (*pcVar7)();
      }
      (*pcVar7)(plVar6,param_1);
    }
    teedev_ctx_put(*param_1);
    kfree(param_1);
    tee_device_put(lVar8);
  }
  else {
    if (iVar5 < 1) {
      refcount_warn_saturate(piVar9,3);
    }
    mutex_unlock(lVar1);
  }
  return;
}


/* ==== FUNC tee_shm_free @ 0010f438 size=28 ==== */

void tee_shm_free(void)

{
  tee_shm_put();
  return;
}


/* ==== FUNC tee_shm_va2pa @ 0010f458 size=84 ==== */

undefined8 tee_shm_va2pa(long param_1,ulong param_2,long *param_3)

{
  ulong uVar1;
  
  if (((((*(byte *)(param_1 + 0x3c) & 1) == 0) ||
       (uVar1 = *(ulong *)(param_1 + 0x10), param_2 < uVar1)) ||
      (uVar1 + *(ulong *)(param_1 + 0x18) <= param_2)) ||
     (*(ulong *)(param_1 + 0x18) <= param_2 - uVar1)) {
    return 0xffffffea;
  }
  if (param_3 != (long *)0x0) {
    *param_3 = *(long *)(param_1 + 8) + (param_2 - uVar1);
  }
  return 0;
}


/* ==== FUNC tee_shm_get_pa @ 0010f4b0 size=56 ==== */

undefined8 tee_shm_get_pa(long param_1,ulong param_2,long *param_3)

{
  if (*(ulong *)(param_1 + 0x18) <= param_2) {
    return 0xffffffea;
  }
  if (param_3 == (long *)0x0) {
    return 0;
  }
  *param_3 = *(long *)(param_1 + 8) + param_2;
  return 0;
}


/* ==== FUNC tee_shm_pa2va @ 0010f4ec size=92 ==== */

ulong tee_shm_pa2va(long param_1,ulong param_2,ulong *param_3)

{
  ulong uVar1;
  
  if ((*(byte *)(param_1 + 0x3c) & 1) == 0) {
    return 0xffffffea;
  }
  uVar1 = *(ulong *)(param_1 + 8);
  if (param_2 < uVar1) {
    return 0xffffffea;
  }
  if (*(ulong *)(param_1 + 0x18) + uVar1 <= param_2) {
    return 0xffffffea;
  }
  if (param_3 != (ulong *)0x0) {
    if (*(ulong *)(param_1 + 0x18) <= param_2 - uVar1) {
      return 0xffffffffffffffea;
    }
    uVar1 = *(long *)(param_1 + 0x10) + (param_2 - uVar1);
    if (0xfffffffffffff000 < uVar1) {
      return uVar1;
    }
    *param_3 = uVar1;
  }
  return 0;
}


/* ==== FUNC tee_shm_get_va @ 0010f54c size=40 ==== */

long tee_shm_get_va(long param_1,ulong param_2)

{
  if (((*(byte *)(param_1 + 0x3c) & 1) == 0) || (*(ulong *)(param_1 + 0x18) <= param_2)) {
    return -0x16;
  }
  return *(long *)(param_1 + 0x10) + param_2;
}


/* ==== FUNC tee_shm_get_from_id @ 0010f578 size=192 ==== */

long * tee_shm_get_from_id(long *param_1,int param_2)

{
  long lVar1;
  uint *puVar2;
  uint uVar3;
  char cVar4;
  bool bVar5;
  long *plVar6;
  undefined8 uVar7;
  long lVar8;
  
  if (param_1 == (long *)0x0) {
    return (long *)0xffffffffffffffea;
  }
  lVar8 = *param_1;
  lVar1 = lVar8 + 0x488;
  mutex_lock(lVar1);
  plVar6 = (long *)idr_find(lVar8 + 0x4b8,(long)param_2);
  if ((plVar6 == (long *)0x0) || ((long *)*plVar6 != param_1)) {
    plVar6 = (long *)0xffffffffffffffea;
  }
  else {
    puVar2 = (uint *)(plVar6 + 7);
    Hint_Prefetch(puVar2,2,0,1);
    do {
      uVar3 = *puVar2;
      cVar4 = '\x01';
      bVar5 = (bool)ExclusiveMonitorPass(puVar2,0x10);
      if (bVar5) {
        *puVar2 = uVar3 + 1;
        cVar4 = ExclusiveMonitorsStatus();
      }
    } while (cVar4 != '\0');
    if (uVar3 == 0) {
      uVar7 = 2;
    }
    else {
      if (-1 < (int)(uVar3 + 1 | uVar3)) goto LAB_0010f5f8;
      uVar7 = 1;
    }
    refcount_warn_saturate(puVar2,uVar7);
  }
LAB_0010f5f8:
  mutex_unlock(lVar1);
  return plVar6;
}


/* ==== FUNC tee_shm_fop_mmap @ 0010f648 size=296 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

int tee_shm_fop_mmap(long param_1,long *param_2)

{
  int iVar1;
  int iVar2;
  ulong uVar3;
  long lVar4;
  
  lVar4 = *(long *)(param_1 + 0xd8);
  if ((*(uint *)(lVar4 + 0x3c) >> 4 & 1) == 0) {
    if ((*(uint *)(lVar4 + 0x3c) >> 8 & 1) == 0) {
      uVar3 = param_2[1] - *param_2;
      if (*(ulong *)(lVar4 + 0x18) >> 0xc < param_2[0xf] + (uVar3 >> 0xc)) {
        _printk(&DAT_001015fa,"tee_shm_fop_mmap");
        iVar1 = -0x16;
      }
      else {
        iVar1 = remap_pfn_range(param_2,*param_2,*(ulong *)(lVar4 + 8) >> 0xc,uVar3,param_2[3]);
      }
    }
    else {
      if (*(long *)(lVar4 + 0x30) != 0) {
        uVar3 = 0;
        iVar1 = 1;
        do {
          iVar2 = remap_pfn_range(param_2,*param_2 + uVar3 * 0x1000,
                                  *(long *)(*(long *)(lVar4 + 0x28) + uVar3 * 8) +
                                  (_memstart_addr >> 0xc) * 0x40 + 0x200000000 >> 6,0x1000,
                                  param_2[3]);
          if (iVar2 != 0) {
            _printk(&DAT_00102262,"tee_shm_fop_mmap");
            return iVar2;
          }
          uVar3 = (ulong)iVar1;
          iVar1 = iVar1 + 1;
        } while (uVar3 < *(ulong *)(lVar4 + 0x30));
      }
      iVar1 = 0;
    }
  }
  else {
    iVar1 = -0x16;
  }
  return iVar1;
}


/* ==== FUNC tee_shm_fop_release @ 0010f774 size=36 ==== */

undefined8 tee_shm_fop_release(undefined8 param_1,long param_2)

{
  tee_shm_put(*(undefined8 *)(param_2 + 0xd8));
  return 0;
}


/* ==== FUNC tee_shm_pool_alloc_res_mem @ 0010f79c size=340 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

ulong * tee_shm_pool_alloc_res_mem(undefined8 *param_1,undefined8 *param_2)

{
  code *pcVar1;
  ulong *puVar2;
  ulong *puVar3;
  long *plVar4;
  ulong *puVar5;
  
  puVar2 = (ulong *)tee_shm_pool_mgr_alloc_res_mem(*param_1,param_1[1],param_1[2],3);
  if (puVar2 < 0xfffffffffffff001) {
    puVar3 = (ulong *)tee_shm_pool_mgr_alloc_res_mem(*param_2,param_2[1],param_2[2],0xc);
    if (puVar3 < (ulong *)0xfffffffffffff001) {
      if ((((puVar2 == (ulong *)0x0) || (plVar4 = (long *)*puVar2, plVar4 == (long *)0x0)) ||
          (*plVar4 == 0)) || (plVar4[1] == 0)) {
        puVar5 = (ulong *)0xffffffffffffffea;
      }
      else {
        puVar5 = (ulong *)0xffffffffffffffea;
        if ((((puVar3 != (ulong *)0x0) && (plVar4[2] != 0)) &&
            ((plVar4 = (long *)*puVar3, plVar4 != (long *)0x0 &&
             ((*plVar4 != 0 && (plVar4[1] != 0)))))) && (plVar4[2] != 0)) {
          puVar5 = (ulong *)kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0x10);
          if (puVar5 == (ulong *)0x0) {
            puVar5 = (ulong *)0xfffffffffffffff4;
          }
          else {
            *puVar5 = (ulong)puVar2;
            puVar5[1] = (ulong)puVar3;
            if (puVar5 < (ulong *)0xfffffffffffff001) {
              return puVar5;
            }
          }
        }
      }
      if (*(int *)(*(code **)(*puVar3 + 0x10) + -4) != -0x364d7c43) {
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10f8a4);
        (*pcVar1)();
      }
      (**(code **)(*puVar3 + 0x10))(puVar3);
    }
    else {
      puVar5 = puVar3;
    }
    if (*(int *)(*(code **)(*puVar2 + 0x10) + -4) != -0x364d7c43) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10f8cc);
      (*pcVar1)();
    }
    (**(code **)(*puVar2 + 0x10))(puVar2);
  }
  else {
    puVar5 = puVar2;
  }
  return puVar5;
}


/* ==== FUNC tee_shm_pool_mgr_alloc_res_mem @ 0010f8f4 size=252 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 *
tee_shm_pool_mgr_alloc_res_mem
          (undefined8 param_1,undefined8 param_2,undefined8 param_3,undefined4 param_4)

{
  int iVar1;
  undefined8 *puVar2;
  long lVar3;
  undefined8 *puVar4;
  
  if ((((uint)param_2 | (uint)param_1 | (uint)param_3) & 0xfff) == 0) {
    puVar2 = (undefined8 *)kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0x10);
    if (puVar2 == (undefined8 *)0x0) {
      puVar4 = (undefined8 *)0xfffffffffffffff4;
    }
    else {
      lVar3 = gen_pool_create(param_4,0xffffffff);
      puVar2[1] = lVar3;
      if (lVar3 == 0) {
        puVar4 = (undefined8 *)0xfffffffffffffff4;
      }
      else {
        gen_pool_set_algo(lVar3,&gen_pool_best_fit,0);
        iVar1 = gen_pool_add_owner(lVar3,param_1,param_2,param_3,0xffffffff,0);
        if (iVar1 == 0) {
          *puVar2 = &pool_ops_generic;
          return puVar2;
        }
        gen_pool_destroy(lVar3);
        puVar4 = (undefined8 *)(long)iVar1;
      }
      kfree(puVar2);
    }
  }
  else {
    puVar4 = (undefined8 *)0xffffffffffffffea;
  }
  return puVar4;
}


/* ==== FUNC tee_shm_pool_alloc @ 0010f9f4 size=168 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long * tee_shm_pool_alloc(long *param_1,long *param_2)

{
  long *plVar1;
  long *plVar2;
  
  if (param_1 == (long *)0x0) {
    return (long *)0xffffffffffffffea;
  }
  plVar2 = (long *)*param_1;
  if (((plVar2 == (long *)0x0) || (*plVar2 == 0)) || (plVar2[1] == 0)) {
    plVar1 = (long *)0xffffffffffffffea;
  }
  else {
    plVar1 = (long *)0xffffffffffffffea;
    if ((((param_2 != (long *)0x0) && (plVar2[2] != 0)) &&
        ((plVar2 = (long *)*param_2, plVar2 != (long *)0x0 && ((*plVar2 != 0 && (plVar2[1] != 0)))))
        ) && (plVar2[2] != 0)) {
      plVar1 = (long *)kmalloc_trace(___tracepoint_mmap_lock_released,0xdc0,0x10);
      if (plVar1 == (long *)0x0) {
        plVar1 = (long *)0xfffffffffffffff4;
      }
      else {
        *plVar1 = (long)param_1;
        plVar1[1] = (long)param_2;
      }
    }
  }
  return plVar1;
}


/* ==== FUNC tee_shm_pool_free @ 0010faa0 size=132 ==== */

void tee_shm_pool_free(long *param_1)

{
  code *pcVar1;
  
  if ((long *)*param_1 != (long *)0x0) {
    pcVar1 = *(code **)(*(long *)*param_1 + 0x10);
    if (*(int *)(pcVar1 + -4) != -0x364d7c43) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10fadc);
      (*pcVar1)();
    }
    (*pcVar1)();
  }
  if ((long *)param_1[1] != (long *)0x0) {
    pcVar1 = *(code **)(*(long *)param_1[1] + 0x10);
    if (*(int *)(pcVar1 + -4) != -0x364d7c43) {
                    /* WARNING: Does not return */
      pcVar1 = (code *)SoftwareBreakpoint(0x8228,0x10fb08);
      (*pcVar1)();
    }
    (*pcVar1)();
  }
  kfree(param_1);
  return;
}


/* ==== FUNC pool_op_gen_alloc @ 0010fb28 size=160 ==== */

undefined8 pool_op_gen_alloc(long param_1,long param_2,long param_3)

{
  int iVar1;
  ulong uVar2;
  void *__s;
  undefined8 uVar3;
  undefined8 uVar4;
  ulong uVar5;
  long lVar6;
  size_t __n;
  
  lVar6 = *(long *)(param_1 + 8);
  iVar1 = 1 << (ulong)(*(uint *)(lVar6 + 0x18) & 0x1f);
  uVar5 = (ulong)iVar1;
  uVar2 = 0;
  if (uVar5 != 0) {
    uVar2 = (ulong)(param_3 + (iVar1 + -1)) / uVar5;
  }
  __n = uVar2 * uVar5;
  __s = (void *)gen_pool_alloc_algo_owner
                          (lVar6,__n,*(undefined8 *)(lVar6 + 0x20),*(undefined8 *)(lVar6 + 0x28),0);
  if (__s == (void *)0x0) {
    uVar4 = 0xfffffff4;
  }
  else {
    memset(__s,0,__n);
    *(void **)(param_2 + 0x10) = __s;
    uVar3 = gen_pool_virt_to_phys(lVar6,__s);
    uVar4 = 0;
    *(size_t *)(param_2 + 0x18) = __n;
    *(undefined8 *)(param_2 + 8) = uVar3;
  }
  return uVar4;
}


/* ==== FUNC pool_op_gen_free @ 0010fbcc size=60 ==== */

void pool_op_gen_free(long param_1,long param_2)

{
  gen_pool_free_owner(*(undefined8 *)(param_1 + 8),*(undefined8 *)(param_2 + 0x10),
                      *(undefined8 *)(param_2 + 0x18),0);
  *(undefined8 *)(param_2 + 0x10) = 0;
  return;
}


/* ==== FUNC pool_op_gen_destroy_poolmgr @ 0010fc0c size=52 ==== */

void pool_op_gen_destroy_poolmgr(long param_1)

{
  gen_pool_destroy(*(undefined8 *)(param_1 + 8));
  kfree(param_1);
  return;
}


/* ==== FUNC reset_global_command_id @ 0010fc44 size=12 ==== */

void reset_global_command_id(void)

{
  g_user_cmd_0 = 0;
  return;
}


/* ==== FUNC send_cmd_to_user @ 0010fc54 size=324 ==== */

undefined4 send_cmd_to_user(int param_1)

{
  long lVar1;
  undefined4 uVar2;
  
  g_user_cmd_0 = param_1;
  if (fileopened == 0) {
    uVar2 = 3;
    _dev_err(&tui_dev,"ERROR %d %s: waiting for userland answer for err!!\n\n",3,"send_cmd_to_user")
    ;
  }
  else {
    complete_all(&user_comp);
    user_comp = 0;
    tuisvc_event_active = 1;
    __wake_up(&tuisvc_event_queue,1,1,0);
    lVar1 = wait_for_completion_timeout(&user_comp,0x4e2);
    uVar2 = 0;
    if (lVar1 == 0) {
      _dev_info(&tui_dev,"%s: No acknowledge from client, timeout!\n\n","send_cmd_to_user");
      uVar2 = 8;
    }
    user_comp = 0;
    if (g_user_rsp == param_1) {
      if (DAT_00100884 < 3) {
        uVar2 = *(undefined4 *)(&DAT_00104158 + (long)(int)DAT_00100884 * 4);
      }
    }
    else {
      uVar2 = 3;
      _dev_err(&tui_dev,"ERROR %d %s: Wrong response id(%d,%d)\n\n",3,"send_cmd_to_user",g_user_rsp,
               param_1);
    }
  }
  g_user_cmd_0 = 0;
  return uVar2;
}


/* ==== FUNC tui_get_panel_vendor @ 0010fda0 size=48 ==== */

void tui_get_panel_vendor(void)

{
  gpio_to_desc(0x152);
  gpiod_direction_input();
  gpio_to_desc(0x152);
  gpiod_get_raw_value();
  return;
}


/* ==== FUNC tui_process_tuisvc_callback @ 0010fdd4 size=620 ==== */

int tui_process_tuisvc_callback
              (undefined8 *param_1,ulong *param_2,undefined8 param_3,undefined4 *param_4)

{
  size_t sVar1;
  size_t __n;
  long lVar2;
  undefined4 uVar3;
  ulong uVar4;
  int iVar5;
  int iVar6;
  
  uVar3 = *(undefined4 *)param_1;
  switch(uVar3) {
  case 0:
    _dev_err(&tui_dev,"ERROR %d %s: Notified without command\n",0xffffffff,
             "tui_process_tuisvc_callback");
    return -1;
  case 1:
    iVar5 = send_cmd_to_user(1);
    if (iVar5 != 0) {
LAB_0010ff44:
      _dev_err(&tui_dev,"ERROR %d %s: send_cmd_to_user() failed\n",iVar5,
               "tui_process_tuisvc_callback");
      return iVar5;
    }
    *param_2 = (ulong)DAT_00100888;
    param_2[1] = (ulong)DAT_0010088c;
    *param_4 = 0x20;
    iVar6 = 0;
    break;
  case 2:
    iVar5 = send_cmd_to_user(2);
    iVar6 = 0;
    if (iVar5 != 0) goto LAB_0010ff44;
    break;
  case 3:
    iVar5 = send_cmd_to_user(3);
    if (iVar5 != 0) goto LAB_0010ff44;
    *param_1 = 0;
    iVar6 = 0;
    break;
  case 4:
    __n = param_1[1];
    lVar2 = param_1[2];
    if (lVar2 == 0) {
      iVar5 = send_cmd_to_user(4);
      if (iVar5 != 0) goto LAB_0010ff44;
      tui_font_2 = tui_shm_get_data_byid(DAT_0010089c);
      if (tui_font_2 == -0x16) {
        _dev_err(&tui_dev,"ERROR %d %s: failed to get shm byid, name=%s\n",0xffffffea,
                 "tui_process_tuisvc_callback",&DAT_00100888);
        return -0x16;
      }
      tui_font_1 = *(long *)(tui_font_2 + 0x18);
      tui_font_0 = DAT_001008a0;
    }
    if (tui_font_0 <= __n + lVar2) {
      __n = tui_font_0 - lVar2;
    }
    memcpy(param_2,(void *)(tui_font_1 + lVar2),__n);
    uVar4 = tui_font_0;
    sVar1 = tui_font_0;
    if (lVar2 != 0) {
      sVar1 = __n;
    }
    param_1[1] = sVar1;
    *param_4 = (int)__n;
    if (__n + lVar2 < uVar4) {
      iVar6 = 0;
    }
    else {
      tui_font_1 = 0;
      tui_font_0 = 0;
      tui_shm_delete_fd(tui_font_2,*(undefined4 *)(tui_font_2 + 0x10));
      tui_shm_free(tui_font_2);
      iVar6 = 0;
      tui_font_2 = 0;
    }
    break;
  default:
    iVar6 = 1;
    _dev_err(&tui_dev,"ERROR %d %s: Unknown command\n",1,"tui_process_tuisvc_callback");
  }
  _dev_info(&tui_dev,"%s: return 0x%08x to cmd 0x%08x\n","tui_process_tuisvc_callback",iVar6,uVar3);
  return iVar6;
}


/* ==== FUNC tui_receive_request @ 00110044 size=24 ==== */

undefined8 tui_receive_request(undefined4 *param_1)

{
  *param_1 = g_user_cmd_0;
  return 0;
}


/* ==== FUNC tui_send_response @ 00110060 size=172 ==== */

undefined8 tui_send_response(undefined8 *param_1)

{
  long lVar1;
  ulong uVar2;
  undefined8 uVar3;
  
  uVar2 = param_1[1];
  if (uVar2 < 0x29) {
    uVar3 = *param_1;
    __check_object_size(&g_user_rsp,uVar2,0);
    lVar1 = _copy_from_user(&g_user_rsp,uVar3,uVar2);
    if (lVar1 == 0) {
      complete(&user_comp);
      return 0;
    }
  }
  else {
    __copy_overflow(0x28,uVar2);
  }
  _dev_err(&tui_dev,"ERROR %d %s: tui_send_response copy_from_user fail\n",0xfffffff2,
           "tui_send_response");
  return 0xfffffff2;
}


/* ==== FUNC mitee_tui_init @ 00110110 size=724 ==== */

ulong mitee_tui_init(void)

{
  long lVar1;
  uint uVar2;
  ulong uVar3;
  char *pcVar4;
  undefined4 local_3c;
  long local_38;
  
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  local_3c = 0;
  dev_set_name(&tui_dev,&DAT_00103572);
  _dev_info(&tui_dev,"%s: Loading mitee-tui module.\n","mitee_tui_init");
  _dev_info(&tui_dev,"%s: =============== Running MITEE TUI Kernel ===============\n",
            "mitee_tui_init");
  fileopened = 0;
  uVar2 = alloc_chrdev_region(&local_3c,0,1,"mitee-tui");
  if (uVar2 == 0) {
    cdev_init(&tui_cdev,&tui_fops);
    DAT_00100928 = &__this_module;
    uVar2 = cdev_add(&tui_cdev,local_3c,1);
    if (uVar2 == 0) {
      mitee_tui_init_tui_class = class_create("tui_cls");
      uVar3 = device_create(mitee_tui_init_tui_class,0,local_3c,0,"mitee-tui");
      dev_tlc_tui = uVar3;
      if (0xfffffffffffff000 < uVar3) goto LAB_001102a8;
      uVar2 = alloc_chrdev_region(&local_3c,0,1,"mitee-tui-supp");
      if (uVar2 != 0) {
        pcVar4 = "ERROR %d %s: Unable to allocate Trusted UI supp device number\n";
        goto LAB_0011031c;
      }
      cdev_init(&tui_supp_cdev,&tui_fops);
      DAT_001009b0 = &__this_module;
      uVar2 = cdev_add(&tui_supp_cdev,local_3c,1);
      if (uVar2 == 0) {
        mitee_tui_init_tui_class = class_create("tui_supp_cls");
        dev_tui_supp = device_create(mitee_tui_init_tui_class,0,local_3c,0,"mitee-tui-supp");
        if (dev_tui_supp < 0xfffffffffffff001) {
          token = mitee_smc_notify_connect(0,0xa0b0c0d);
          _dev_info(&tui_dev,"%s: get mitee_tui connect token: %x\n\n","mitee_tui_init",token);
          tuiIdr_llvm_16865380988438463287 = 0x800000400000000;
          DAT_001009e8 = 0;
          DAT_001009f0 = 0;
          __mutex_init(&tui_shm_init___key_llvm_16865380988438463287,"&tuiMutex",
                       &tui_shm_init___key_llvm_16865380988438463287);
          uVar3 = 0;
          tuisvc_event_active = 0;
        }
        else {
          uVar3 = dev_tui_supp & 0xffffffff;
        }
        goto LAB_001102a8;
      }
      pcVar4 = "ERROR %d %s: Unable to add Trusted UI supp char device\n";
    }
    else {
      pcVar4 = "ERROR %d %s: Unable to add Trusted UI char device\n";
    }
    uVar3 = (ulong)uVar2;
    _dev_err(&tui_dev,pcVar4,uVar3,"mitee_tui_init");
    unregister_chrdev_region(local_3c,1);
  }
  else {
    pcVar4 = "ERROR %d %s: Unable to allocate Trusted UI device number\n";
LAB_0011031c:
    uVar3 = (ulong)uVar2;
    _dev_err(&tui_dev,pcVar4,uVar3,"mitee_tui_init");
  }
LAB_001102a8:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar3 & 0xffffffff;
}


/* ==== FUNC mitee_tui_exit @ 001103e8 size=104 ==== */

undefined8 mitee_tui_exit(void)

{
  unregister_chrdev_region(DAT_00100948,1);
  cdev_del(&tui_cdev);
  unregister_chrdev_region(DAT_001009d0,1);
  cdev_del(&tui_supp_cdev);
  idr_destroy(&tuiIdr_llvm_16865380988438463287);
  return 0;
}


/* ==== FUNC tui_poll @ 00110454 size=116 ==== */

undefined8 tui_poll(undefined8 param_1,undefined8 *param_2)

{
  undefined8 uVar1;
  code *pcVar2;
  
  if ((param_2 != (undefined8 *)0x0) && (pcVar2 = (code *)*param_2, pcVar2 != (code *)0x0)) {
    if (*(int *)(pcVar2 + -4) != 0x7db4acb9) {
                    /* WARNING: Does not return */
      pcVar2 = (code *)SoftwareBreakpoint(0x8228,0x110490);
      (*pcVar2)();
    }
    (*pcVar2)(param_1,&tuisvc_event_queue,param_2);
  }
  if (tuisvc_event_active == 1) {
    uVar1 = 0x41;
    tuisvc_event_active = 0;
  }
  else {
    uVar1 = 0;
  }
  return uVar1;
}


/* ==== FUNC tui_ioctl @ 001104d0 size=632 ==== */

void tui_ioctl(undefined8 param_1,uint param_2,undefined8 param_3)

{
  long lVar1;
  int iVar2;
  int iVar3;
  long lVar4;
  undefined8 local_48;
  undefined8 uStack_40;
  long local_38;
  
  lVar4 = sp_el0;
  local_38 = *(long *)(lVar4 + 0x620);
  if ((param_2 & 0xff00) != 0x7400) {
    lVar4 = -0x16;
    goto LAB_00110508;
  }
  _dev_info(&tui_dev,"%s: mitee-tui module: ioctl 0x%x +++\n","tui_ioctl",param_2);
  if (param_2 == 0x7403) {
    local_48 = 0;
    uStack_40 = 0;
    lVar4 = _copy_from_user(&local_48,param_3,0x10);
    if (lVar4 != 0) {
      lVar4 = -0xe;
      goto LAB_00110508;
    }
    iVar2 = tui_send_response(&local_48);
    if (iVar2 != 0) {
      lVar4 = (long)iVar2;
      goto LAB_00110508;
    }
    goto LAB_001106cc;
  }
  iVar2 = 0;
  switch(param_2) {
  case 0x7401:
    break;
  case 0x7402:
    local_48 = CONCAT44(local_48._4_4_,g_user_cmd_0);
    lVar4 = _copy_to_user(param_3,&local_48,4);
    if (lVar4 == 0) goto LAB_001106cc;
    iVar2 = -0xe;
    _dev_err(&tui_dev,"ERROR %d %s: tui copy to user failed!\n",0xfffffff2,"tui_ioctl");
    break;
  default:
    _dev_err(&tui_dev,"ERROR %d %s: Unknown ioctl (%u)!\n",0xffffffe7,"tui_ioctl",param_2);
    lVar4 = -0x19;
    goto LAB_00110508;
  case 0x7404:
    _dev_info(&tui_dev,"%s: tui-free tui buffer\n","tui_ioctl");
    goto LAB_001106cc;
  case 0x7405:
    if (token + 1U < 2) {
      token = mitee_smc_notify_connect(0,0xa0b0c0d);
    }
    _dev_info(&tui_dev,"%s:  mitee_tui check connect token: %x\n\n","tui_ioctl",token);
    iVar3 = mitee_smc_notify_signal(0,token,0xc);
    iVar2 = 0;
    if (iVar3 != 0) {
      _dev_err(&tui_dev,"ERROR %d %s: notify signal failed!, ret = %d\n\n",iVar3,"tui_ioctl",iVar3);
      goto LAB_001106cc;
    }
    break;
  case 0x7406:
    mitee_rpc_register_callback(1,3,tui_process_tuisvc_callback);
LAB_001106cc:
    iVar2 = 0;
    break;
  case 0x7407:
    iVar2 = tui_ioctl_tui_shm_alloc(param_3);
    break;
  case 0x7408:
    iVar2 = tui_ioctl_tui_shm_free(param_3);
  }
  _dev_info(&tui_dev,"%s: mitee-tui module: ioctl 0x%x ret=%d +++\n","tui_ioctl",param_2,iVar2);
  lVar4 = (long)iVar2;
LAB_00110508:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(lVar4);
  }
  return;
}


/* ==== FUNC tui_open @ 0011074c size=92 ==== */

undefined8 tui_open(void)

{
  char cVar1;
  bool bVar2;
  
  _dev_info(&tui_dev,"%s: TUI file opened\n","tui_open");
  Hint_Prefetch(0x100874,2,0,1);
  do {
    cVar1 = '\x01';
    bVar2 = (bool)ExclusiveMonitorPass(0x100874,0x10);
    if (bVar2) {
      cVar1 = ExclusiveMonitorsStatus();
      fileopened = fileopened + 1;
    }
  } while (cVar1 != '\0');
  return 0;
}


/* THUNK tui_release @ 001107bc -> FUN_001107d8 */
/* ==== FUNC FUN_001107d8 @ 001107d8 size=44 ==== */

undefined8 FUN_001107d8(void)

{
  char cVar1;
  bool bVar2;
  
  Hint_Prefetch(0x100874,2,0,1);
  do {
    cVar1 = '\x01';
    bVar2 = (bool)ExclusiveMonitorPass(0x100874,0x10);
    if (bVar2) {
      cVar1 = ExclusiveMonitorsStatus();
      fileopened = fileopened + -1;
    }
  } while (cVar1 != '\0');
  DataMemoryBarrier(2,3);
  return 0;
}


/* ==== FUNC tui_ioctl_tui_shm_alloc @ 00110804 size=332 ==== */

ulong tui_ioctl_tui_shm_alloc(undefined8 param_1)

{
  undefined4 uVar1;
  long lVar2;
  ulong uVar3;
  char *pcVar4;
  undefined8 uVar5;
  undefined8 local_50;
  undefined8 local_48;
  undefined8 local_40;
  undefined8 local_38;
  undefined8 local_30;
  long local_28;
  
  lVar2 = sp_el0;
  local_28 = *(long *)(lVar2 + 0x620);
  local_38 = 0;
  local_30 = 0;
  local_48 = 0;
  local_40 = 0;
  local_50 = 0;
  lVar2 = _copy_from_user(&local_50,param_1,0x28);
  if (lVar2 == 0) {
    if ((int)local_38 == 0) {
      local_38 = CONCAT44(local_38._4_4_,1);
      uVar3 = tui_shm_alloc(local_40,1);
      if (uVar3 < 0xfffffffffffff001) {
        local_38 = CONCAT44(*(undefined4 *)(uVar3 + 0x14),(int)local_38);
        uVar1 = tui_shm_create_fd(&local_50,uVar3);
        local_30 = CONCAT44(local_30._4_4_,uVar1);
        lVar2 = _copy_to_user(param_1,&local_50,0x28);
        if (lVar2 == 0) {
          uVar3 = 0;
          goto LAB_00110920;
        }
        pcVar4 = "ERROR %d %s: failed to copy_to_user\n";
        goto LAB_0011090c;
      }
      pcVar4 = "ERROR %d %s: an error occured in tui_shm_alloc\n";
      uVar5 = 0xfffffff4;
    }
    else {
      pcVar4 = "ERROR %d %s: shm flags is invalid\n";
      uVar5 = 0xffffffea;
      uVar3 = 0xffffffea;
    }
  }
  else {
    pcVar4 = "ERROR %d %s: failed to copy_from_user\n";
LAB_0011090c:
    uVar5 = 0xfffffff2;
    uVar3 = 0xfffffff2;
  }
  _dev_err(&tui_dev,pcVar4,uVar5,"tui_ioctl_tui_shm_alloc");
LAB_00110920:
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar3 & 0xffffffff;
}


/* ==== FUNC tui_ioctl_tui_shm_free @ 00110950 size=260 ==== */

undefined8 tui_ioctl_tui_shm_free(undefined8 param_1)

{
  long lVar1;
  char *pcVar2;
  undefined8 uVar3;
  undefined8 local_50;
  undefined8 local_48;
  undefined8 uStack_40;
  undefined8 local_38;
  undefined8 uStack_30;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_38 = 0;
  uStack_30 = 0;
  local_48 = 0;
  uStack_40 = 0;
  local_50 = 0;
  lVar1 = _copy_from_user(&local_50,param_1,0x28);
  if (lVar1 == 0) {
    if ((int)local_38 == 0) {
      lVar1 = tui_shm_get_data_byid(local_38._4_4_);
      if (lVar1 != -0x16) {
        tui_shm_delete_fd(lVar1,*(undefined4 *)(lVar1 + 0x10));
        tui_shm_free(lVar1);
        uVar3 = 0;
        goto LAB_001109c0;
      }
      pcVar2 = "ERROR %d %s: an error occured in tui_shm_get_from_id\n";
    }
    else {
      pcVar2 = "ERROR %d %s: shm flags is invalid\n";
    }
    uVar3 = 0xffffffea;
    _dev_err(&tui_dev,pcVar2,0xffffffea,"tui_ioctl_tui_shm_free");
  }
  else {
    _dev_err(&tui_dev,"ERROR %d %s: failed to copy_from_user\n",0xfffffff2,"tui_ioctl_tui_shm_free")
    ;
    uVar3 = 0xffffffea;
  }
LAB_001109c0:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar3;
}


/* ==== FUNC tui_shm_init @ 00110a58 size=80 ==== */

undefined8 tui_shm_init(void)

{
  tuiIdr_llvm_16865380988438463287 = 0x800000400000000;
  DAT_001009e8 = 0;
  DAT_001009f0 = 0;
  __mutex_init(&tui_shm_init___key_llvm_16865380988438463287,"&tuiMutex",
               &tui_shm_init___key_llvm_16865380988438463287);
  return 0;
}


/* ==== FUNC tui_shm_deinit @ 00110aac size=40 ==== */

undefined8 tui_shm_deinit(void)

{
  idr_destroy(&tuiIdr_llvm_16865380988438463287);
  return 0;
}


/* ==== FUNC tui_shm_alloc @ 00110ad8 size=360 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long tui_shm_alloc(long param_1,uint param_2)

{
  undefined4 uVar1;
  long lVar2;
  long lVar3;
  ulong uVar4;
  
  if ((param_2 & 1) == 0) {
    _dev_err(&tui_dev,"ERROR %d %s: shm flags is invalid\n",0xffffffea,"tui_shm_alloc");
    lVar2 = -0x16;
  }
  else {
    lVar2 = kmalloc_trace(_destroy_workqueue,0xdc0,0x30);
    if (lVar2 == 0) {
      _dev_err(&tui_dev,"ERROR %d %s: fail to kzalloc shm\n",0xfffffff4,"tui_shm_alloc");
      lVar2 = -0xc;
    }
    else {
      uVar4 = param_1 + 0xfffU & 0xfffffffffffff000;
      *(uint *)(lVar2 + 0x28) = param_2 | 2;
      lVar3 = vmalloc_user(uVar4);
      if (lVar3 == 0) {
        _dev_err(&tui_dev,"ERROR %d %s: fail to vmalloc_user page, size:%zu\n",0xfffffff4,
                 "tui_shm_alloc",uVar4);
      }
      else {
        *(long *)(lVar2 + 0x18) = lVar3;
        *(ulong *)(lVar2 + 0x20) = uVar4;
        mutex_lock(&tui_shm_init___key_llvm_16865380988438463287);
        uVar1 = idr_alloc(&tuiIdr_llvm_16865380988438463287,lVar2,1,0,0xcc0);
        *(undefined4 *)(lVar2 + 0x14) = uVar1;
        mutex_unlock(&tui_shm_init___key_llvm_16865380988438463287);
        if (-1 < *(int *)(lVar2 + 0x14)) {
          return lVar2;
        }
        _dev_err(&tui_dev,"ERROR %d %s: fail to idr_alloc shm id\n",0xffffffea,"tui_shm_alloc");
        vfree(lVar3);
      }
      kfree(lVar2);
      lVar2 = 0;
    }
  }
  return lVar2;
}


/* ==== FUNC tui_shm_free @ 00110c44 size=156 ==== */

void tui_shm_free(long param_1)

{
  mutex_lock(&tui_shm_init___key_llvm_16865380988438463287);
  if (((*(byte *)(param_1 + 0x28) >> 1 & 1) != 0) && (0 < *(int *)(param_1 + 0x14))) {
    _dev_info(&tui_dev,"%s: free shm, name=%s\n\n","tui_shm_free",param_1);
    idr_remove(&tuiIdr_llvm_16865380988438463287,(long)*(int *)(param_1 + 0x14));
    if (*(long *)(param_1 + 0x18) != 0) {
      vfree();
    }
    if (param_1 != 0) {
      kfree(param_1);
    }
  }
  mutex_unlock(&tui_shm_init___key_llvm_16865380988438463287);
  return;
}


/* ==== FUNC tui_shm_create_fd @ 00110ce4 size=304 ==== */

int tui_shm_create_fd(char *param_1,void *param_2)

{
  code *pcVar1;
  int iVar2;
  size_t __n;
  
  mutex_lock(&tui_shm_init___key_llvm_16865380988438463287);
  if (((param_1 == (char *)0x0) || ((*(uint *)((long)param_2 + 0x28) >> 1 & 1) == 0)) ||
     (*param_1 == '\0')) {
    iVar2 = -0x16;
    _dev_err(&tui_dev,"ERROR %d %s: shm flags is invalid\n",0xffffffea,"tui_shm_create_fd");
  }
  else {
    iVar2 = anon_inode_getfd(param_1,&tui_shm_fops,param_2,2);
    if (iVar2 < 0) {
      _dev_err(&tui_dev,"ERROR %d %s: failed to create anon fd, err=%d\n",0xffffffea,
               "tui_shm_create_fd",iVar2);
      iVar2 = -0xc;
    }
    else {
      __n = strlen(param_1);
      if ((0x10 < __n) && ((tui_shm_create_fd___already_done & 1) == 0)) {
        tui_shm_create_fd___already_done = 1;
        __warn_printk("memcpy: detected field-spanning write (size %zu) of single %s (size %zu)\n",
                      __n,
                      "field \"shm->name\" at ../vendor/xiaomi/proprietary/kernelmodules/mitee_drv/src/tui/tui_shm.c:154"
                      ,0x10);
                    /* WARNING: Does not return */
        pcVar1 = (code *)SoftwareBreakpoint(0x800,0x110e14);
        (*pcVar1)();
      }
      memcpy(param_2,param_1,__n);
      *(int *)((long)param_2 + 0x10) = iVar2;
      mutex_unlock(&tui_shm_init___key_llvm_16865380988438463287);
    }
  }
  return iVar2;
}


/* ==== FUNC tui_shm_delete_fd @ 00110e1c size=104 ==== */

void tui_shm_delete_fd(undefined *param_1)

{
  undefined *puVar1;
  
  mutex_lock(&tui_shm_init___key_llvm_16865380988438463287);
  puVar1 = &DAT_00101250;
  if (param_1 != (undefined *)0x0) {
    puVar1 = param_1;
  }
  _dev_info(&tui_dev,"%s: not release fd, and close fd in userspace, name=%s\n\n",
            "tui_shm_delete_fd",puVar1);
  mutex_unlock(&tui_shm_init___key_llvm_16865380988438463287);
  return;
}


/* ==== FUNC tui_shm_get_data_byid @ 00110e88 size=132 ==== */

long tui_shm_get_data_byid(int param_1)

{
  long lVar1;
  
  mutex_lock(&tui_shm_init___key_llvm_16865380988438463287);
  lVar1 = idr_find(&tuiIdr_llvm_16865380988438463287,(long)param_1);
  if (lVar1 == 0) {
    _dev_err(&tui_dev,"ERROR %d %s: failed to get data by anonid, err=%d\n",0xffffffea,
             "tui_shm_get_data_byid",param_1);
    lVar1 = -0x16;
  }
  mutex_unlock(&tui_shm_init___key_llvm_16865380988438463287);
  return lVar1;
}


/* ==== FUNC tui_shm_fop_mmap @ 00110f10 size=172 ==== */

int tui_shm_fop_mmap(long param_1,long *param_2)

{
  int iVar1;
  char *pcVar2;
  long lVar3;
  
  lVar3 = *(long *)(param_1 + 0xd8);
  if ((*(byte *)(lVar3 + 0x28) >> 1 & 1) == 0) {
    iVar1 = -0x16;
    pcVar2 = "ERROR %d %s: shm flags is invalid\n";
  }
  else if (*(ulong *)(lVar3 + 0x20) >> 0xc < param_2[0xf] + ((ulong)(param_2[1] - *param_2) >> 0xc))
  {
    iVar1 = -0x16;
    pcVar2 = "ERROR %d %s: vma size is over shm_size, error\n";
  }
  else {
    iVar1 = remap_vmalloc_range(param_2,*(undefined8 *)(lVar3 + 0x18));
    if (-1 < iVar1) {
      return iVar1;
    }
    iVar1 = -0xc;
    pcVar2 = "ERROR %d %s: mmap: remap failed with error\n";
  }
  _dev_err(&tui_dev,pcVar2,0xffffffea,"tui_shm_fop_mmap");
  return iVar1;
}


/* ==== FUNC tui_shm_fop_release @ 00110fc0 size=76 ==== */

undefined8 tui_shm_fop_release(undefined8 param_1,long param_2)

{
  undefined *puVar1;
  
  puVar1 = &DAT_00101250;
  if (*(undefined **)(param_2 + 0xd8) != (undefined *)0x0) {
    puVar1 = *(undefined **)(param_2 + 0xd8);
  }
  _dev_info(&tui_dev,"%s: release fd, and not free shm, name=%s\n\n","tui_shm_fop_release",puVar1);
  return 0;
}


/* THUNK down_read @ 00117000 -> <EXTERNAL>::down_read */
/* THUNK up_read @ 00117008 -> <EXTERNAL>::up_read */
/* THUNK preempt_schedule @ 00117010 -> <EXTERNAL>::preempt_schedule */
/* THUNK on_each_cpu_cond_mask @ 00117018 -> <EXTERNAL>::on_each_cpu_cond_mask */
/* THUNK mutex_lock @ 00117030 -> <EXTERNAL>::mutex_lock */
/* THUNK mutex_unlock @ 00117038 -> <EXTERNAL>::mutex_unlock */
/* THUNK wait_for_completion @ 00117040 -> <EXTERNAL>::wait_for_completion */
/* THUNK completion_done @ 00117048 -> <EXTERNAL>::completion_done */
/* THUNK _printk @ 00117050 -> <EXTERNAL>::_printk */
/* THUNK kfree @ 00117058 -> <EXTERNAL>::kfree */
/* THUNK pfn_is_map_memory @ 00117060 -> <EXTERNAL>::pfn_is_map_memory */
/* THUNK __init_swait_queue_head @ 00117068 -> <EXTERNAL>::__init_swait_queue_head */
/* THUNK __list_add_valid_or_report @ 00117070 -> <EXTERNAL>::__list_add_valid_or_report */
/* THUNK __list_del_entry_valid_or_report @ 00117078 -> <EXTERNAL>::__list_del_entry_valid_or_report */
/* THUNK complete @ 00117080 -> <EXTERNAL>::complete */
/* THUNK d_path @ 00117088 -> <EXTERNAL>::d_path */
/* THUNK strncmp @ 00117090 -> <EXTERNAL>::strncmp */
/* THUNK fortify_panic @ 00117098 -> <EXTERNAL>::fortify_panic */
/* THUNK strlen @ 001170a0 -> <EXTERNAL>::strlen */
/* THUNK kmalloc_trace @ 001170a8 -> <EXTERNAL>::kmalloc_trace */
/* THUNK __kmalloc @ 001170b0 -> <EXTERNAL>::__kmalloc */
/* THUNK mas_find @ 001170c8 -> <EXTERNAL>::mas_find */
/* THUNK __mutex_init @ 00117100 -> <EXTERNAL>::__mutex_init */
/* THUNK destroy_workqueue @ 00117108 -> <EXTERNAL>::destroy_workqueue */
/* THUNK platform_device_alloc @ 00117110 -> <EXTERNAL>::platform_device_alloc */
/* THUNK platform_device_add @ 00117118 -> <EXTERNAL>::platform_device_add */
/* THUNK __init_waitqueue_head @ 00117120 -> <EXTERNAL>::__init_waitqueue_head */
/* THUNK snprintf @ 00117128 -> <EXTERNAL>::snprintf */
/* THUNK kthread_create_on_node @ 00117130 -> <EXTERNAL>::kthread_create_on_node */
/* THUNK set_user_nice @ 00117138 -> <EXTERNAL>::set_user_nice */
/* THUNK wake_up_process @ 00117140 -> <EXTERNAL>::wake_up_process */
/* THUNK platform_device_del @ 00117148 -> <EXTERNAL>::platform_device_del */
/* THUNK memunmap @ 00117150 -> <EXTERNAL>::memunmap */
/* THUNK of_find_compatible_node @ 00117158 -> <EXTERNAL>::of_find_compatible_node */
/* THUNK of_property_count_elems_of_size @ 00117160 -> <EXTERNAL>::of_property_count_elems_of_size */
/* THUNK of_property_read_variable_u32_array @ 00117168 -> <EXTERNAL>::of_property_read_variable_u32_array */
/* THUNK of_find_property @ 00117170 -> <EXTERNAL>::of_find_property */
/* THUNK memremap @ 00117178 -> <EXTERNAL>::memremap */
/* THUNK down @ 00117180 -> <EXTERNAL>::down */
/* THUNK up @ 00117188 -> <EXTERNAL>::up */
/* THUNK __wake_up @ 00117190 -> <EXTERNAL>::__wake_up */
/* THUNK kthread_stop @ 00117198 -> <EXTERNAL>::kthread_stop */
/* THUNK bus_for_each_dev @ 001171a8 -> <EXTERNAL>::bus_for_each_dev */
/* THUNK dev_set_name @ 001171b0 -> <EXTERNAL>::dev_set_name */
/* THUNK device_register @ 001171b8 -> <EXTERNAL>::device_register */
/* THUNK device_unregister @ 001171c0 -> <EXTERNAL>::device_unregister */
/* THUNK __free_pages @ 001171c8 -> <EXTERNAL>::__free_pages */
/* THUNK sg_next @ 001171d0 -> <EXTERNAL>::sg_next */
/* THUNK sg_free_table @ 001171d8 -> <EXTERNAL>::sg_free_table */
/* THUNK sg_alloc_table @ 001171e0 -> <EXTERNAL>::sg_alloc_table */
/* THUNK __alloc_pages @ 001171e8 -> <EXTERNAL>::__alloc_pages */
/* THUNK kvmalloc_node @ 001171f0 -> <EXTERNAL>::kvmalloc_node */
/* THUNK _dev_err @ 001171f8 -> <EXTERNAL>::_dev_err */
/* THUNK proc_create_data @ 00117200 -> <EXTERNAL>::proc_create_data */
/* THUNK proc_remove @ 00117208 -> <EXTERNAL>::proc_remove */
/* THUNK atomic_notifier_chain_register @ 00117210 -> <EXTERNAL>::atomic_notifier_chain_register */
/* THUNK nonseekable_open @ 00117218 -> <EXTERNAL>::nonseekable_open */
/* THUNK __copy_overflow @ 00117220 -> <EXTERNAL>::__copy_overflow */
/* THUNK __check_object_size @ 00117228 -> <EXTERNAL>::__check_object_size */
/* THUNK __arch_copy_to_user @ 00117230 -> <EXTERNAL>::__arch_copy_to_user */
/* THUNK msm_minidump_add_region @ 00117238 -> <EXTERNAL>::msm_minidump_add_region */
/* THUNK atomic_notifier_chain_unregister @ 00117240 -> <EXTERNAL>::atomic_notifier_chain_unregister */
/* THUNK alloc_pages_exact @ 00117250 -> <EXTERNAL>::alloc_pages_exact */
/* THUNK free_pages_exact @ 00117258 -> <EXTERNAL>::free_pages_exact */
/* THUNK idr_destroy @ 00117260 -> <EXTERNAL>::idr_destroy */
/* THUNK idr_alloc @ 00117268 -> <EXTERNAL>::idr_alloc */
/* THUNK idr_find @ 00117270 -> <EXTERNAL>::idr_find */
/* THUNK idr_remove @ 00117278 -> <EXTERNAL>::idr_remove */
/* THUNK init_wait_entry @ 00117280 -> <EXTERNAL>::init_wait_entry */
/* THUNK prepare_to_wait_event @ 00117288 -> <EXTERNAL>::prepare_to_wait_event */
/* THUNK schedule @ 00117290 -> <EXTERNAL>::schedule */
/* THUNK finish_wait @ 00117298 -> <EXTERNAL>::finish_wait */
/* THUNK atomic_notifier_call_chain @ 001172a0 -> <EXTERNAL>::atomic_notifier_call_chain */
/* THUNK ktime_get_real_ts64 @ 001172a8 -> <EXTERNAL>::ktime_get_real_ts64 */
/* THUNK ghd_rm_mem_reclaim @ 001172b8 -> <EXTERNAL>::ghd_rm_mem_reclaim */
/* THUNK __platform_driver_register @ 001172c0 -> <EXTERNAL>::__platform_driver_register */
/* THUNK platform_driver_unregister @ 001172c8 -> <EXTERNAL>::platform_driver_unregister */
/* THUNK __rcu_read_lock @ 001172d0 -> <EXTERNAL>::__rcu_read_lock */
/* THUNK rht_bucket_nested @ 001172d8 -> <EXTERNAL>::rht_bucket_nested */
/* THUNK __rcu_read_unlock @ 001172e0 -> <EXTERNAL>::__rcu_read_unlock */
/* THUNK sg_alloc_table_from_pages_segment @ 001172e8 -> <EXTERNAL>::sg_alloc_table_from_pages_segment */
/* THUNK ghd_rm_mem_share @ 001172f0 -> <EXTERNAL>::ghd_rm_mem_share */
/* THUNK rhashtable_insert_slow @ 001172f8 -> <EXTERNAL>::rhashtable_insert_slow */
/* THUNK rht_bucket_nested_insert @ 00117300 -> <EXTERNAL>::rht_bucket_nested_insert */
/* THUNK queue_work_on @ 00117308 -> <EXTERNAL>::queue_work_on */
/* THUNK hyp_assign_table @ 00117310 -> <EXTERNAL>::hyp_assign_table */
/* THUNK __rht_bucket_nested @ 00117318 -> <EXTERNAL>::__rht_bucket_nested */
/* THUNK ghd_rm_mem_lend @ 00117320 -> <EXTERNAL>::ghd_rm_mem_lend */
/* THUNK gh_rm_register_notifier @ 00117328 -> <EXTERNAL>::gh_rm_register_notifier */
/* THUNK gh_msgq_register @ 00117330 -> <EXTERNAL>::gh_msgq_register */
/* THUNK rhashtable_init @ 00117338 -> <EXTERNAL>::rhashtable_init */
/* THUNK devm_kmalloc @ 00117340 -> <EXTERNAL>::devm_kmalloc */
/* THUNK of_address_to_resource @ 00117348 -> <EXTERNAL>::of_address_to_resource */
/* THUNK __of_parse_phandle_with_args @ 00117350 -> <EXTERNAL>::__of_parse_phandle_with_args */
/* THUNK dma_alloc_attrs @ 00117358 -> <EXTERNAL>::dma_alloc_attrs */
/* THUNK ghd_rm_get_vmid @ 00117360 -> <EXTERNAL>::ghd_rm_get_vmid */
/* THUNK qcom_scm_assign_mem @ 00117368 -> <EXTERNAL>::qcom_scm_assign_mem */
/* THUNK kthread_should_stop @ 00117370 -> <EXTERNAL>::kthread_should_stop */
/* THUNK gh_msgq_recv @ 00117378 -> <EXTERNAL>::gh_msgq_recv */
/* THUNK __const_udelay @ 00117380 -> <EXTERNAL>::__const_udelay */
/* THUNK gh_msgq_send @ 00117388 -> <EXTERNAL>::gh_msgq_send */
/* THUNK _raw_spin_lock @ 00117390 -> <EXTERNAL>::_raw_spin_lock */
/* THUNK _raw_spin_unlock @ 00117398 -> <EXTERNAL>::_raw_spin_unlock */
/* THUNK rhashtable_free_and_destroy @ 001173a0 -> <EXTERNAL>::rhashtable_free_and_destroy */
/* THUNK bcmp @ 001173a8 -> <EXTERNAL>::bcmp */
/* THUNK msleep_interruptible @ 001173b8 -> <EXTERNAL>::msleep_interruptible */
/* THUNK i2c_get_adapter @ 001173c0 -> <EXTERNAL>::i2c_get_adapter */
/* THUNK i2c_put_adapter @ 001173c8 -> <EXTERNAL>::i2c_put_adapter */
/* THUNK i2c_transfer @ 001173d0 -> <EXTERNAL>::i2c_transfer */
/* THUNK down_write @ 001173d8 -> <EXTERNAL>::down_write */
/* THUNK up_write @ 001173e0 -> <EXTERNAL>::up_write */
/* THUNK idr_get_next @ 001173e8 -> <EXTERNAL>::idr_get_next */
/* THUNK wait_for_completion_interruptible @ 001173f0 -> <EXTERNAL>::wait_for_completion_interruptible */
/* THUNK in_egroup_p @ 001173f8 -> <EXTERNAL>::in_egroup_p */
/* THUNK cdev_init @ 00117400 -> <EXTERNAL>::cdev_init */
/* THUNK device_initialize @ 00117408 -> <EXTERNAL>::device_initialize */
/* THUNK unregister_chrdev_region @ 00117410 -> <EXTERNAL>::unregister_chrdev_region */
/* THUNK cdev_device_add @ 00117418 -> <EXTERNAL>::cdev_device_add */
/* THUNK cdev_device_del @ 00117420 -> <EXTERNAL>::cdev_device_del */
/* THUNK put_device @ 00117428 -> <EXTERNAL>::put_device */
/* THUNK class_find_device @ 00117430 -> <EXTERNAL>::class_find_device */
/* THUNK class_create @ 00117438 -> <EXTERNAL>::class_create */
/* THUNK alloc_chrdev_region @ 00117440 -> <EXTERNAL>::alloc_chrdev_region */
/* THUNK bus_register @ 00117448 -> <EXTERNAL>::bus_register */
/* THUNK class_destroy @ 00117450 -> <EXTERNAL>::class_destroy */
/* THUNK bus_unregister @ 00117458 -> <EXTERNAL>::bus_unregister */
/* THUNK refcount_warn_saturate @ 00117460 -> <EXTERNAL>::refcount_warn_saturate */
/* THUNK crypto_alloc_shash @ 00117468 -> <EXTERNAL>::crypto_alloc_shash */
/* THUNK crypto_shash_update @ 00117470 -> <EXTERNAL>::crypto_shash_update */
/* THUNK crypto_shash_final @ 00117478 -> <EXTERNAL>::crypto_shash_final */
/* THUNK crypto_destroy_tfm @ 00117480 -> <EXTERNAL>::crypto_destroy_tfm */
/* THUNK _find_next_zero_bit @ 00117488 -> <EXTERNAL>::_find_next_zero_bit */
/* THUNK vmalloc @ 00117498 -> <EXTERNAL>::vmalloc */
/* THUNK vfree @ 001174a0 -> <EXTERNAL>::vfree */
/* THUNK __arch_copy_from_user @ 001174a8 -> <EXTERNAL>::__arch_copy_from_user */
/* THUNK scnprintf @ 001174b0 -> <EXTERNAL>::scnprintf */
/* THUNK add_uevent_var @ 001174b8 -> <EXTERNAL>::add_uevent_var */
/* THUNK pin_user_pages_fast @ 001174c8 -> <EXTERNAL>::pin_user_pages_fast */
/* THUNK anon_inode_getfd @ 001174d0 -> <EXTERNAL>::anon_inode_getfd */
/* THUNK is_vmalloc_addr @ 001174d8 -> <EXTERNAL>::is_vmalloc_addr */
/* THUNK vmalloc_to_page @ 001174e0 -> <EXTERNAL>::vmalloc_to_page */
/* THUNK unpin_user_pages @ 001174e8 -> <EXTERNAL>::unpin_user_pages */
/* THUNK __folio_put @ 001174f0 -> <EXTERNAL>::__folio_put */
/* THUNK remap_pfn_range @ 00117500 -> <EXTERNAL>::remap_pfn_range */
/* THUNK gen_pool_create @ 00117510 -> <EXTERNAL>::gen_pool_create */
/* THUNK gen_pool_set_algo @ 00117518 -> <EXTERNAL>::gen_pool_set_algo */
/* THUNK gen_pool_destroy @ 00117528 -> <EXTERNAL>::gen_pool_destroy */
/* THUNK gen_pool_add_owner @ 00117530 -> <EXTERNAL>::gen_pool_add_owner */
/* THUNK gen_pool_virt_to_phys @ 00117538 -> <EXTERNAL>::gen_pool_virt_to_phys */
/* THUNK gen_pool_alloc_algo_owner @ 00117540 -> <EXTERNAL>::gen_pool_alloc_algo_owner */
/* THUNK gen_pool_free_owner @ 00117548 -> <EXTERNAL>::gen_pool_free_owner */
/* THUNK complete_all @ 00117550 -> <EXTERNAL>::complete_all */
/* THUNK wait_for_completion_timeout @ 00117558 -> <EXTERNAL>::wait_for_completion_timeout */
/* THUNK _dev_info @ 00117560 -> <EXTERNAL>::_dev_info */
/* THUNK cdev_add @ 00117568 -> <EXTERNAL>::cdev_add */
/* THUNK device_create @ 00117570 -> <EXTERNAL>::device_create */
/* THUNK cdev_del @ 00117578 -> <EXTERNAL>::cdev_del */
/* THUNK gpiod_direction_input @ 00117580 -> <EXTERNAL>::gpiod_direction_input */
/* THUNK gpio_to_desc @ 00117588 -> <EXTERNAL>::gpio_to_desc */
/* THUNK gpiod_get_raw_value @ 00117590 -> <EXTERNAL>::gpiod_get_raw_value */
/* THUNK vmalloc_user @ 00117598 -> <EXTERNAL>::vmalloc_user */
/* THUNK __warn_printk @ 001175a0 -> <EXTERNAL>::__warn_printk */
/* THUNK remap_vmalloc_range @ 001175a8 -> <EXTERNAL>::remap_vmalloc_range */
/* THUNK memset @ 001175b0 -> <EXTERNAL>::memset */
/* THUNK __stack_chk_fail @ 001175b8 -> <EXTERNAL>::__stack_chk_fail */
/* THUNK memcpy @ 001175c8 -> <EXTERNAL>::memcpy */
