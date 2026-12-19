/* ==== FUNC strategy_pd_auth_probe @ 001007fc size=212 ==== */

undefined8 strategy_pd_auth_probe(long param_1)

{
  long lVar1;
  long *plVar2;
  undefined8 uVar3;
  
  __mca_log_info("[pd_auth]%s:%d probe begin\n","strategy_pd_auth_probe",0x163);
  lVar1 = param_1 + 0x10;
  plVar2 = (long *)devm_kmalloc(lVar1,0x10,0xdc0);
  if (plVar2 == (long *)0x0) {
    __mca_log_err("[pd_auth]%s:%d out of memory\n","strategy_pd_auth_probe",0x166);
    uVar3 = 0xfffffff4;
  }
  else {
    *plVar2 = lVar1;
    *(undefined4 *)(plVar2 + 1) = 0;
    *(long **)(param_1 + 0xa8) = plVar2;
    mca_sysfs_init_attrs(0x100000,&strategy_pd_auth_sysfs_field_tbl,0xb);
    mca_sysfs_create_link_group("typec","strategy_pd_auth",lVar1,&strategy_pd_auth_sysfs_attr_group)
    ;
    __mca_log_err("[pd_auth]%s:%d probe end\n","strategy_pd_auth_probe",0x16e);
    uVar3 = 0;
  }
  return uVar3;
}


/* ==== FUNC strategy_pd_auth_remove @ 001008d4 size=60 ==== */

undefined8 strategy_pd_auth_remove(long param_1)

{
  mca_sysfs_remove_link_group
            ("typec","strategy_pd_auth",param_1 + 0x10,&strategy_pd_auth_sysfs_attr_group);
  return 0;
}


/* ==== FUNC strategy_pd_auth_shutdown @ 00100914 size=4 ==== */

void strategy_pd_auth_shutdown(void)

{
  return;
}


/* ==== FUNC strategy_pd_auth_sysfs_show @ 0010091c size=1648 ==== */

ulong strategy_pd_auth_sysfs_show(long param_1,undefined8 *param_2,uint *param_3)

{
  byte bVar1;
  code *pcVar2;
  undefined4 uVar3;
  int iVar4;
  int iVar5;
  uint uVar6;
  long lVar7;
  ulong uVar8;
  size_t sVar9;
  size_t sVar10;
  long lVar11;
  char *pcVar12;
  undefined4 uVar13;
  char *pcVar14;
  byte *pbVar15;
  undefined8 uVar16;
  ulong uVar17;
  ulong uVar18;
  byte *pbVar19;
  ulong uVar20;
  char cVar21;
  char cVar22;
  undefined4 *puVar23;
  undefined1 auVar24 [16];
  int iStack_284;
  int aiStack_280 [2];
  long lStack_278;
  char **ppcStack_270;
  code *pcStack_268;
  ulong uStack_260;
  int iStack_248;
  undefined4 uStack_244;
  byte abStack_240 [40];
  undefined8 uStack_218;
  undefined8 uStack_210;
  undefined8 uStack_208;
  undefined8 uStack_200;
  undefined8 uStack_1f8;
  undefined8 uStack_1f0;
  undefined8 uStack_1e8;
  undefined8 uStack_1e0;
  long lStack_1d8;
  char *pcStack_1d0;
  code *pcStack_1c8;
  char local_184 [4];
  undefined8 local_180;
  undefined8 local_178;
  uint local_170;
  uint local_16c;
  undefined8 local_168;
  undefined8 uStack_160;
  undefined8 local_158;
  undefined8 uStack_150;
  undefined8 local_148;
  undefined8 uStack_140;
  undefined8 local_138;
  undefined8 uStack_130;
  ulong local_128;
  ulong local_120;
  undefined8 uStack_118;
  undefined8 local_110;
  undefined8 uStack_108;
  undefined8 local_100;
  ulong local_f8;
  ulong local_f0;
  ulong local_e8;
  ulong local_e0;
  char local_d8 [16];
  undefined8 local_c8;
  undefined8 uStack_c0;
  undefined8 local_b8;
  undefined8 uStack_b0;
  undefined8 local_a8;
  undefined8 uStack_a0;
  undefined8 local_98;
  undefined8 uStack_90;
  ulong local_88;
  undefined8 uStack_80;
  undefined8 local_78;
  undefined8 uStack_70;
  undefined8 local_68;
  undefined8 uStack_60;
  char local_58 [16];
  undefined8 local_48;
  
  lVar7 = sp_el0;
  local_48 = *(long *)(lVar7 + 0x620);
  local_170 = 0;
  local_180 = 0;
  local_178 = 0;
  uVar3 = protocol_class_pd_get_port_num();
  local_184[0] = '\0';
  local_138 = 0;
  uStack_130 = 0;
  local_148 = 0;
  uStack_140 = 0;
  local_158 = 0;
  uStack_150 = 0;
  local_168 = 0;
  uStack_160 = 0;
  if ((*(long *)(param_1 + 0x98) == 0) ||
     (lVar7 = mca_sysfs_lookup_attr(*param_2,&strategy_pd_auth_sysfs_field_tbl,0xb), lVar7 == 0)) {
    uVar8 = 0xffffffffffffffff;
    goto LAB_00100b10;
  }
  switch(*(undefined4 *)(lVar7 + 0x20)) {
  case 1:
    local_16c = 0;
    local_68 = 0;
    uStack_60 = 0;
    local_78 = 0;
    uStack_70 = 0;
    local_88 = 0;
    uStack_80 = 0;
    local_98 = 0;
    uStack_90 = 0;
    local_a8 = 0;
    uStack_a0 = 0;
    local_b8 = 0;
    uStack_b0 = 0;
    local_c8 = 0;
    uStack_c0 = 0;
    local_d8[0] = '\0';
    local_d8[1] = '\0';
    local_d8[2] = '\0';
    local_d8[3] = '\0';
    local_d8[4] = '\0';
    local_d8[5] = '\0';
    local_d8[6] = '\0';
    local_d8[7] = '\0';
    local_d8[8] = '\0';
    local_d8[9] = '\0';
    local_d8[10] = '\0';
    local_d8[0xb] = '\0';
    local_d8[0xc] = '\0';
    local_d8[0xd] = '\0';
    local_d8[0xe] = '\0';
    local_d8[0xf] = '\0';
    local_e8 = 0;
    local_e0 = 0;
    local_f8 = 0;
    local_f0 = 0;
    local_100 = 0;
    local_110 = 0;
    uStack_108 = 0;
    local_120 = 0;
    uStack_118 = 0;
    local_128 = 0;
    iVar4 = protocol_class_pd_get_vdm_cmd(uVar3,&local_16c,&local_128);
    uVar8 = (ulong)local_16c;
    switch(uVar8) {
    case 0:
    case 4:
    case 6:
    case 7:
    case 9:
      goto switchD_00100a2c_caseD_0;
    case 1:
      uVar8 = local_128 & 0xffffffff;
      pcVar14 = "%d,%x\n";
      uVar16 = 1;
      break;
    case 2:
      uVar8 = local_120 & 0xffffffff;
      pcVar14 = "%d,%d\n";
      uVar16 = 2;
      break;
    case 3:
      uVar8 = local_128 >> 0x20;
      pcVar14 = "%d,%d\n";
      uVar16 = 3;
      break;
    case 5:
      if (iVar4 != 0) {
        __mca_log_err("[pd_auth]%s:%d get auth data failed, rc = %d\n",
                      "strategy_pd_auth_get_vdm_cmd",0x55,iVar4);
        pcVar14 = "%d,Null\n";
        uVar8 = (ulong)(local_16c + 0x32);
        goto LAB_00100b08;
      }
      pcVar14 = "%08lx";
      local_58[0] = '\0';
      local_58[1] = '\0';
      local_58[2] = '\0';
      local_58[3] = '\0';
      local_58[4] = '\0';
      local_58[5] = '\0';
      local_58[6] = '\0';
      local_58[7] = '\0';
      local_58[8] = '\0';
      local_58[9] = '\0';
      local_58[10] = '\0';
      local_58[0xb] = '\0';
      local_58[0xc] = '\0';
      local_58[0xd] = '\0';
      local_58[0xe] = '\0';
      local_58[0xf] = '\0';
      uVar8 = local_f8;
      snprintf(local_58,0x10,"%08lx",local_f8);
      sVar9 = strnlen(local_d8,0x80);
      if ((0x80 < sVar9) || (sVar10 = strnlen(local_58,0x10), 0x10 < sVar10)) goto LAB_00100f74;
      if (sVar10 == 0x10) goto LAB_00100f80;
      if (sVar9 < 0x80) {
        uVar8 = sVar10 + sVar9;
        if (0x7f < uVar8) {
          sVar10 = 0x7f - sVar9;
        }
        if (0x7f < uVar8) {
          uVar8 = 0x7f;
        }
        memcpy(local_d8 + sVar9,local_58,sVar10);
        local_d8[uVar8] = '\0';
      }
      pcVar14 = "%08lx";
      local_58[0] = '\0';
      local_58[1] = '\0';
      local_58[2] = '\0';
      local_58[3] = '\0';
      local_58[4] = '\0';
      local_58[5] = '\0';
      local_58[6] = '\0';
      local_58[7] = '\0';
      local_58[8] = '\0';
      local_58[9] = '\0';
      local_58[10] = '\0';
      local_58[0xb] = '\0';
      local_58[0xc] = '\0';
      local_58[0xd] = '\0';
      local_58[0xe] = '\0';
      local_58[0xf] = '\0';
      uVar8 = local_f0;
      snprintf(local_58,0x10,"%08lx",local_f0);
      sVar9 = strnlen(local_d8,0x80);
      if (sVar9 < 0x81) {
        sVar10 = strnlen(local_58,0x10);
        if (0x10 < sVar10) goto LAB_00100f74;
        if (sVar10 == 0x10) goto LAB_00100f80;
        if (sVar9 < 0x80) {
          uVar8 = sVar10 + sVar9;
          if (0x7f < uVar8) {
            sVar10 = 0x7f - sVar9;
          }
          if (0x7f < uVar8) {
            uVar8 = 0x7f;
          }
          memcpy(local_d8 + sVar9,local_58,sVar10);
          local_d8[uVar8] = '\0';
        }
        pcVar14 = "%08lx";
        local_58[0] = '\0';
        local_58[1] = '\0';
        local_58[2] = '\0';
        local_58[3] = '\0';
        local_58[4] = '\0';
        local_58[5] = '\0';
        local_58[6] = '\0';
        local_58[7] = '\0';
        local_58[8] = '\0';
        local_58[9] = '\0';
        local_58[10] = '\0';
        local_58[0xb] = '\0';
        local_58[0xc] = '\0';
        local_58[0xd] = '\0';
        local_58[0xe] = '\0';
        local_58[0xf] = '\0';
        uVar8 = local_e8;
        snprintf(local_58,0x10,"%08lx",local_e8);
        sVar9 = strnlen(local_d8,0x80);
        if (0x80 < sVar9) goto LAB_00100f74;
        sVar10 = strnlen(local_58,0x10);
        if (0x10 < sVar10) goto LAB_00100f74;
        if (sVar10 != 0x10) {
          if (sVar9 < 0x80) {
            uVar8 = sVar10 + sVar9;
            if (0x7f < uVar8) {
              sVar10 = 0x7f - sVar9;
            }
            if (0x7f < uVar8) {
              uVar8 = 0x7f;
            }
            memcpy(local_d8 + sVar9,local_58,sVar10);
            local_d8[uVar8] = '\0';
          }
          pcVar14 = "%08lx";
          local_58[0] = '\0';
          local_58[1] = '\0';
          local_58[2] = '\0';
          local_58[3] = '\0';
          local_58[4] = '\0';
          local_58[5] = '\0';
          local_58[6] = '\0';
          local_58[7] = '\0';
          local_58[8] = '\0';
          local_58[9] = '\0';
          local_58[10] = '\0';
          local_58[0xb] = '\0';
          local_58[0xc] = '\0';
          local_58[0xd] = '\0';
          local_58[0xe] = '\0';
          local_58[0xf] = '\0';
          uVar8 = local_e0;
          snprintf(local_58,0x10,"%08lx",local_e0);
          sVar9 = strnlen(local_d8,0x80);
          if (sVar9 < 0x81) {
            sVar10 = strnlen(local_58,0x10);
            if (sVar10 < 0x11) {
              if (sVar10 != 0x10) {
                if (sVar9 < 0x80) {
                  uVar8 = sVar10 + sVar9;
                  if (0x7f < uVar8) {
                    sVar10 = 0x7f - sVar9;
                  }
                  if (0x7f < uVar8) {
                    uVar8 = 0x7f;
                  }
                  memcpy(local_d8 + sVar9,local_58,sVar10);
                  local_d8[uVar8] = '\0';
                }
                goto LAB_00100f50;
              }
              goto LAB_00100f80;
            }
          }
          goto LAB_00100f74;
        }
      }
      else {
LAB_00100f74:
        fortify_panic("strnlen");
      }
LAB_00100f80:
      fortify_panic("__fortify_strlen");
      auVar24 = func_0x06b2f7a8();
      pcStack_1c8 = strategy_pd_auth_sysfs_store;
      lVar7 = sp_el0;
      lStack_1d8 = *(long *)(lVar7 + 0x620);
      lVar7 = *(long *)(auVar24._0_8_ + 0x98);
      iStack_248 = 0;
      pcStack_1d0 = local_58 + 0x18;
      uVar3 = protocol_class_pd_get_port_num();
      if ((lVar7 == 0) ||
         (lVar11 = mca_sysfs_lookup_attr(*auVar24._8_8_,&strategy_pd_auth_sysfs_field_tbl,0xb),
         lVar11 == 0)) {
        uVar8 = 0xffffffffffffffff;
        goto switchD_00101014_caseD_2;
      }
      switch(*(undefined4 *)(lVar11 + 0x20)) {
      case 1:
        uStack_244 = 0;
        uStack_1e8 = 0;
        uStack_1e0 = 0;
        uStack_1f8 = 0;
        uStack_1f0 = 0;
        uStack_208 = 0;
        uStack_200 = 0;
        uStack_218 = 0;
        uStack_210 = 0;
        abStack_240[0x18] = 0;
        abStack_240[0x19] = 0;
        abStack_240[0x1a] = 0;
        abStack_240[0x1b] = 0;
        abStack_240[0x1c] = 0;
        abStack_240[0x1d] = 0;
        abStack_240[0x1e] = 0;
        abStack_240[0x1f] = 0;
        abStack_240[0x20] = 0;
        abStack_240[0x21] = 0;
        abStack_240[0x22] = 0;
        abStack_240[0x23] = 0;
        abStack_240[0x24] = 0;
        abStack_240[0x25] = 0;
        abStack_240[0x26] = 0;
        abStack_240[0x27] = 0;
        abStack_240[8] = 0;
        abStack_240[9] = 0;
        abStack_240[10] = 0;
        abStack_240[0xb] = 0;
        abStack_240[0xc] = 0;
        abStack_240[0xd] = 0;
        abStack_240[0xe] = 0;
        abStack_240[0xf] = 0;
        abStack_240[0x10] = 0;
        abStack_240[0x11] = 0;
        abStack_240[0x12] = 0;
        abStack_240[0x13] = 0;
        abStack_240[0x14] = 0;
        abStack_240[0x15] = 0;
        abStack_240[0x16] = 0;
        abStack_240[0x17] = 0;
        abStack_240[0] = 0;
        abStack_240[1] = 0;
        abStack_240[2] = 0;
        abStack_240[3] = 0;
        abStack_240[4] = 0;
        abStack_240[5] = 0;
        abStack_240[6] = 0;
        abStack_240[7] = 0;
        iVar4 = sscanf(pcVar14,"%d,%s\n",&uStack_244,&uStack_218);
        if (iVar4 == 0) goto switchD_00101014_caseD_2;
        __mca_log_info("[pd_auth]%s:%d buf:%s cmd:%d, buffer:%s\n","strategy_pd_auth_set_vdm_cmd",
                       0xea,pcVar14,uStack_244,&uStack_218);
        bVar1 = (byte)uStack_218;
        sVar9 = strnlen((char *)&uStack_218,0x40);
        if (0x40 < sVar9) {
LAB_00101354:
          fortify_panic("strnlen");
LAB_00101360:
          fortify_panic("__fortify_strlen");
          pcStack_268 = strategy_pd_auth_fail_report_dfx;
          lVar7 = sp_el0;
          lStack_278 = *(long *)(lVar7 + 0x620);
          ppcStack_270 = &pcStack_1d0;
          uStack_260 = uVar8;
          uVar3 = protocol_class_pd_get_port_num();
          aiStack_280[1] = 0;
          iStack_284 = 0;
          aiStack_280[0] = 0;
          uVar8 = platform_class_buckchg_ops_get_online(0,&iStack_284);
          if ((iStack_284 != 0) &&
             (uVar8 = protocol_class_pd_get_adapter_svid(uVar3,aiStack_280),
             aiStack_280[0] == 0x2717)) {
            protocol_class_pd_get_adapter_id(uVar3,aiStack_280 + 1);
            uVar8 = mca_charge_mievent_report(0,aiStack_280 + 1,1);
          }
          lVar7 = sp_el0;
          if (*(long *)(lVar7 + 0x620) != lStack_278) {
                    /* WARNING: Subroutine does not return */
            __stack_chk_fail();
          }
          return uVar8;
        }
        if (sVar9 == 0x40) goto LAB_00101360;
        sVar9 = strnlen((char *)&uStack_218,0x40);
        if (0x40 < sVar9) goto LAB_00101354;
        if (sVar9 == 0x40) goto LAB_00101360;
        uVar17 = sVar9 >> 1 & 0x7fffffff;
        uVar6 = (uint)sVar9;
        if (uVar6 < 2) {
          if (uVar6 == 0) goto LAB_0010130c;
          uVar20 = 0;
LAB_001012e4:
          cVar21 = -0x37;
          if (0x2c < bVar1 - 0x3a) {
            cVar21 = -0x30;
          }
          abStack_240[uVar20] = cVar21 + bVar1;
          iVar4 = 1;
        }
        else {
          uVar20 = 0;
          uVar18 = uVar17 - 1;
          if (0x1f < uVar18) {
            uVar18 = 0x20;
          }
          pbVar15 = (byte *)&uStack_218;
          do {
            if (uVar20 == 0x20) goto LAB_00101350;
            pbVar19 = pbVar15 + 2;
            cVar21 = '\t';
            if (0x2c < pbVar15[1] - 0x3a) {
              cVar21 = '\0';
            }
            cVar22 = '\t';
            if (0x2c < *pbVar15 - 0x3a) {
              cVar22 = '\0';
            }
            abStack_240[uVar20] = cVar21 + pbVar15[1] & 0xf | (cVar22 + *pbVar15) * '\x10';
            uVar20 = uVar20 + 1;
            pbVar15 = pbVar19;
          } while (uVar17 != uVar20);
          if ((sVar9 & 1) != 0) {
            if (((0x1e < uVar18) || (uVar18 * 2 - 0x3e < 0xffffffffffffffc0)) || (0x4f < uVar6)) {
LAB_00101350:
                    /* WARNING: Does not return */
              pcVar2 = (code *)SoftwareBreakpoint(1,0x101354);
              (*pcVar2)();
            }
            bVar1 = *pbVar19;
            uVar20 = uVar17;
            goto LAB_001012e4;
          }
LAB_0010130c:
          iVar4 = 0;
        }
        iVar4 = iVar4 + (int)uVar17;
        pbVar15 = abStack_240;
        uVar13 = uStack_244;
        break;
      default:
        goto switchD_00101014_caseD_2;
      case 6:
        iVar4 = sscanf(pcVar14,"%d\n",&iStack_248);
        if (iVar4 == 1) {
          protocol_class_pd_set_verify_process(uVar3,iStack_248);
          uStack_218 = CONCAT44(uStack_218._4_4_,(uint)(iStack_248 == 0));
          if (iStack_248 == 0) {
            mca_event_block_notify(1,7,&uStack_218);
          }
          goto switchD_00101014_caseD_2;
        }
        pcVar12 = "[pd_auth]%s:%d verify process value invalid %s\n";
        uVar16 = 0x11d;
        goto LAB_001012c4;
      case 7:
        iVar4 = sscanf(pcVar14,"%d\n",&iStack_248);
        if (iVar4 == 1) {
          __mca_log_info("[pd_auth]%s:%d set pd verified %d\n","strategy_pd_auth_sysfs_store",300,
                         iStack_248);
          protocol_class_pd_set_pd_verifed(uVar3,iStack_248);
          if (iStack_248 == 0) {
            strategy_pd_auth_fail_report_dfx();
          }
          else {
            puVar23 = (undefined4 *)(lVar7 + 8);
            *puVar23 = 0xc;
            mca_event_block_notify(1,5,puVar23);
          }
          goto switchD_00101014_caseD_2;
        }
        pcVar12 = "[pd_auth]%s:%d verified value invalid %s\n";
        uVar16 = 0x129;
LAB_001012c4:
        __mca_log_err(pcVar12,"strategy_pd_auth_sysfs_store",uVar16,pcVar14);
        uVar8 = 0xffffffffffffffea;
        goto switchD_00101014_caseD_2;
      case 10:
        __mca_log_info("[pd_auth]%s:%d set data_role: %s\n","strategy_pd_auth_sysfs_store",0x137,
                       pcVar14);
        iVar4 = strncmp(pcVar14,"ufp",3);
        if (iVar4 == 0) {
          iStack_248 = 1;
        }
        else {
          iVar4 = strncmp(pcVar14,"dfp",3);
          if (iVar4 != 0) {
            uVar8 = 0xffffffffffffffea;
            goto switchD_00101014_caseD_2;
          }
          iStack_248 = 2;
        }
        pbVar15 = (byte *)&iStack_248;
        uVar3 = 0;
        iVar4 = 4;
        uVar13 = 200;
      }
      protocol_class_pd_request_vdm_cmd(uVar3,uVar13,pbVar15,iVar4);
switchD_00101014_caseD_2:
      lVar7 = sp_el0;
      if (*(long *)(lVar7 + 0x620) != lStack_1d8) {
                    /* WARNING: Subroutine does not return */
        __stack_chk_fail();
      }
      return uVar8;
    case 8:
      uVar8 = local_120 >> 0x20;
      pcVar14 = "%d,%d";
      uVar16 = 8;
      break;
    default:
      if ((9 < local_16c - 0x32) && (9 < local_16c - 100)) {
        __mca_log_err("[pd_auth]%s:%d feedbak cmd:%d is not support\n",
                      "strategy_pd_auth_get_vdm_cmd",0x62);
LAB_00100f50:
        iVar4 = snprintf((char *)param_3,0x1000,"%d,%s\n",local_16c,local_d8);
        goto LAB_00100b0c;
      }
      goto switchD_00100a2c_caseD_0;
    }
    iVar4 = snprintf((char *)param_3,0x1000,pcVar14,uVar16,uVar8);
    break;
  case 2:
    protocol_class_pd_get_current_state(uVar3,&local_168,0x40);
    iVar4 = snprintf((char *)param_3,0x1000,"%s\n",&local_168);
    break;
  case 3:
    protocol_class_pd_get_adapter_id(uVar3,&local_170);
    uVar8 = (ulong)local_170;
    pcVar14 = "%08x\n";
    goto LAB_00100b08;
  case 4:
    protocol_class_pd_get_product_vdo(uVar3,(long)&local_178 + 4);
    uVar8 = local_178 >> 0x20;
    pcVar14 = "%08X\n";
    goto LAB_00100b08;
  case 5:
    protocol_class_pd_get_adapter_svid(uVar3,&local_178);
    uVar8 = local_178 & 0xffffffff;
    pcVar14 = "%04x\n";
    goto LAB_00100b08;
  case 6:
    protocol_class_pd_get_verify_process(uVar3,(long)&local_180 + 4);
    uVar6 = local_180._4_4_;
    goto LAB_00100af8;
  case 7:
    protocol_class_pd_get_pd_verifed(uVar3,&local_180);
    uVar6 = (uint)local_180;
LAB_00100af8:
    uVar8 = (ulong)uVar6;
    pcVar14 = "%d\n";
LAB_00100b08:
    iVar4 = snprintf((char *)param_3,0x1000,pcVar14,uVar8);
    break;
  case 8:
    iVar5 = protocol_class_pd_get_power_role(uVar3,local_184);
    iVar4 = 0;
    if (iVar5 != 0) {
      iVar4 = 5;
      *(undefined2 *)(param_3 + 1) = 10;
      *param_3 = 0x656e6f6e;
    }
    if (local_184[0] == '\x01') {
      iVar4 = 7;
      param_3[0] = 0x72756f73;
      param_3[1] = 0xa6563;
    }
    else if (local_184[0] == '\0') {
      uVar6 = 0x6b6e6973;
      goto LAB_00100bec;
    }
    break;
  case 9:
    local_88 = local_88 & 0xffffffff00000000;
    local_98 = 0;
    uStack_90 = 0;
    local_a8 = 0;
    uStack_a0 = 0;
    local_b8 = 0;
    uStack_b0 = 0;
    local_c8 = 0;
    uStack_c0 = 0;
    local_d8[0] = '\0';
    local_d8[1] = '\0';
    local_d8[2] = '\0';
    local_d8[3] = '\0';
    local_d8[4] = '\0';
    local_d8[5] = '\0';
    local_d8[6] = '\0';
    local_d8[7] = '\0';
    local_d8[8] = '\0';
    local_d8[9] = '\0';
    local_d8[10] = '\0';
    local_d8[0xb] = '\0';
    local_d8[0xc] = '\0';
    local_d8[0xd] = '\0';
    local_d8[0xe] = '\0';
    local_d8[0xf] = '\0';
    protocol_class_pd_get_pdos(uVar3,local_d8,7);
    if ((int)local_c8 == 0) {
      iVar4 = 6;
      *(undefined4 *)((long)param_3 + 3) = 0xa6573;
      *param_3 = 0x736c6166;
    }
    else {
      uVar6 = 0x65757274;
LAB_00100bec:
      *(undefined2 *)(param_3 + 1) = 10;
      iVar4 = 5;
      *param_3 = uVar6;
    }
    break;
  case 10:
    protocol_class_pd_get_data_role(uVar3,local_184);
    uVar16 = s_unknown_00100494._0_8_;
    if (local_184[0] == '\x02') {
      uVar6 = 0x6664;
    }
    else {
      if (local_184[0] != '\x01') {
        iVar4 = 8;
        *(undefined1 *)(param_3 + 2) = 0;
        *(undefined8 *)param_3 = uVar16;
        break;
      }
      uVar6 = 0x6675;
    }
    *(undefined1 *)(param_3 + 1) = 0;
    *param_3 = uVar6 | 0xa700000;
    iVar4 = 4;
    break;
  default:
    iVar4 = 0;
  }
LAB_00100b0c:
  uVar8 = (ulong)iVar4;
LAB_00100b10:
  lVar7 = sp_el0;
  if (*(long *)(lVar7 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar8);
  }
  return uVar8;
switchD_00100a2c_caseD_0:
  pcVar14 = "%d,Null\n";
  goto LAB_00100b08;
}


/* ==== FUNC strategy_pd_auth_sysfs_store @ 00100f90 size=988 ==== */

undefined8
strategy_pd_auth_sysfs_store(long param_1,undefined8 *param_2,char *param_3,undefined8 param_4)

{
  byte bVar1;
  code *pcVar2;
  undefined4 uVar3;
  uint uVar4;
  int iVar5;
  long lVar6;
  size_t sVar7;
  char *pcVar8;
  int iVar9;
  undefined8 uVar10;
  byte *pbVar11;
  ulong uVar12;
  ulong uVar13;
  byte *pbVar14;
  ulong uVar15;
  char cVar16;
  char cVar17;
  long lVar18;
  undefined4 *puVar19;
  int iStack_f4;
  int aiStack_f0 [2];
  long lStack_e8;
  byte *pbStack_e0;
  code *pcStack_d8;
  undefined8 uStack_d0;
  int local_b8;
  int local_b4;
  byte local_b0 [40];
  undefined8 local_88;
  undefined8 uStack_80;
  undefined8 local_78;
  undefined8 uStack_70;
  undefined8 local_68;
  undefined8 uStack_60;
  undefined8 local_58;
  undefined8 uStack_50;
  undefined8 local_48;
  
  lVar18 = sp_el0;
  local_48 = *(long *)(lVar18 + 0x620);
  lVar18 = *(long *)(param_1 + 0x98);
  local_b8 = 0;
  uVar3 = protocol_class_pd_get_port_num();
  if ((lVar18 == 0) ||
     (lVar6 = mca_sysfs_lookup_attr(*param_2,&strategy_pd_auth_sysfs_field_tbl,0xb), lVar6 == 0)) {
    param_4 = 0xffffffffffffffff;
    goto switchD_00101014_caseD_2;
  }
  switch(*(undefined4 *)(lVar6 + 0x20)) {
  case 1:
    local_b4 = 0;
    local_58 = 0;
    uStack_50 = 0;
    local_68 = 0;
    uStack_60 = 0;
    local_78 = 0;
    uStack_70 = 0;
    local_88 = 0;
    uStack_80 = 0;
    local_b0[0x18] = 0;
    local_b0[0x19] = 0;
    local_b0[0x1a] = 0;
    local_b0[0x1b] = 0;
    local_b0[0x1c] = 0;
    local_b0[0x1d] = 0;
    local_b0[0x1e] = 0;
    local_b0[0x1f] = 0;
    local_b0[0x20] = 0;
    local_b0[0x21] = 0;
    local_b0[0x22] = 0;
    local_b0[0x23] = 0;
    local_b0[0x24] = 0;
    local_b0[0x25] = 0;
    local_b0[0x26] = 0;
    local_b0[0x27] = 0;
    local_b0[8] = 0;
    local_b0[9] = 0;
    local_b0[10] = 0;
    local_b0[0xb] = 0;
    local_b0[0xc] = 0;
    local_b0[0xd] = 0;
    local_b0[0xe] = 0;
    local_b0[0xf] = 0;
    local_b0[0x10] = 0;
    local_b0[0x11] = 0;
    local_b0[0x12] = 0;
    local_b0[0x13] = 0;
    local_b0[0x14] = 0;
    local_b0[0x15] = 0;
    local_b0[0x16] = 0;
    local_b0[0x17] = 0;
    local_b0[0] = 0;
    local_b0[1] = 0;
    local_b0[2] = 0;
    local_b0[3] = 0;
    local_b0[4] = 0;
    local_b0[5] = 0;
    local_b0[6] = 0;
    local_b0[7] = 0;
    iVar5 = sscanf(param_3,"%d,%s\n",&local_b4,(char *)&local_88);
    if (iVar5 == 0) goto switchD_00101014_caseD_2;
    __mca_log_info("[pd_auth]%s:%d buf:%s cmd:%d, buffer:%s\n","strategy_pd_auth_set_vdm_cmd",0xea,
                   param_3,local_b4,&local_88);
    bVar1 = (byte)local_88;
    sVar7 = strnlen((char *)&local_88,0x40);
    if (0x40 < sVar7) {
LAB_00101354:
      fortify_panic("strnlen");
LAB_00101360:
      fortify_panic("__fortify_strlen");
      pcStack_d8 = strategy_pd_auth_fail_report_dfx;
      lVar18 = sp_el0;
      lStack_e8 = *(long *)(lVar18 + 0x620);
      pbStack_e0 = local_b0 + 0x70;
      uStack_d0 = param_4;
      uVar3 = protocol_class_pd_get_port_num();
      aiStack_f0[1] = 0;
      iStack_f4 = 0;
      aiStack_f0[0] = 0;
      uVar10 = platform_class_buckchg_ops_get_online(0,&iStack_f4);
      if ((iStack_f4 != 0) &&
         (uVar10 = protocol_class_pd_get_adapter_svid(uVar3,aiStack_f0), aiStack_f0[0] == 0x2717)) {
        protocol_class_pd_get_adapter_id(uVar3,aiStack_f0 + 1);
        uVar10 = mca_charge_mievent_report(0,aiStack_f0 + 1,1);
      }
      lVar18 = sp_el0;
      if (*(long *)(lVar18 + 0x620) != lStack_e8) {
                    /* WARNING: Subroutine does not return */
        __stack_chk_fail();
      }
      return uVar10;
    }
    if (sVar7 == 0x40) goto LAB_00101360;
    sVar7 = strnlen((char *)&local_88,0x40);
    if (0x40 < sVar7) goto LAB_00101354;
    if (sVar7 == 0x40) goto LAB_00101360;
    uVar12 = sVar7 >> 1 & 0x7fffffff;
    uVar4 = (uint)sVar7;
    if (uVar4 < 2) {
      if (uVar4 != 0) {
        uVar15 = 0;
        goto LAB_001012e4;
      }
LAB_0010130c:
      iVar5 = 0;
    }
    else {
      uVar15 = 0;
      uVar13 = uVar12 - 1;
      if (0x1f < uVar13) {
        uVar13 = 0x20;
      }
      pbVar11 = (byte *)&local_88;
      do {
        if (uVar15 == 0x20) goto LAB_00101350;
        pbVar14 = pbVar11 + 2;
        cVar16 = '\t';
        if (0x2c < pbVar11[1] - 0x3a) {
          cVar16 = '\0';
        }
        cVar17 = '\t';
        if (0x2c < *pbVar11 - 0x3a) {
          cVar17 = '\0';
        }
        local_b0[uVar15] = cVar16 + pbVar11[1] & 0xf | (cVar17 + *pbVar11) * '\x10';
        uVar15 = uVar15 + 1;
        pbVar11 = pbVar14;
      } while (uVar12 != uVar15);
      if ((sVar7 & 1) == 0) goto LAB_0010130c;
      if (((0x1e < uVar13) || (uVar13 * 2 - 0x3e < 0xffffffffffffffc0)) || (0x4f < uVar4)) {
LAB_00101350:
                    /* WARNING: Does not return */
        pcVar2 = (code *)SoftwareBreakpoint(1,0x101354);
        (*pcVar2)();
      }
      bVar1 = *pbVar14;
      uVar15 = uVar12;
LAB_001012e4:
      cVar16 = -0x37;
      if (0x2c < bVar1 - 0x3a) {
        cVar16 = -0x30;
      }
      local_b0[uVar15] = cVar16 + bVar1;
      iVar5 = 1;
    }
    iVar5 = iVar5 + (int)uVar12;
    pbVar11 = local_b0;
    iVar9 = local_b4;
    break;
  default:
    goto switchD_00101014_caseD_2;
  case 6:
    iVar5 = sscanf(param_3,"%d\n",&local_b8);
    if (iVar5 == 1) {
      protocol_class_pd_set_verify_process(uVar3,local_b8);
      local_88 = CONCAT44(local_88._4_4_,(uint)(local_b8 == 0));
      if (local_b8 == 0) {
        mca_event_block_notify(1,7,&local_88);
      }
      goto switchD_00101014_caseD_2;
    }
    pcVar8 = "[pd_auth]%s:%d verify process value invalid %s\n";
    uVar10 = 0x11d;
    goto LAB_001012c4;
  case 7:
    iVar5 = sscanf(param_3,"%d\n",&local_b8);
    if (iVar5 == 1) {
      __mca_log_info("[pd_auth]%s:%d set pd verified %d\n","strategy_pd_auth_sysfs_store",300,
                     local_b8);
      protocol_class_pd_set_pd_verifed(uVar3,local_b8);
      if (local_b8 == 0) {
        strategy_pd_auth_fail_report_dfx();
      }
      else {
        puVar19 = (undefined4 *)(lVar18 + 8);
        *puVar19 = 0xc;
        mca_event_block_notify(1,5,puVar19);
      }
      goto switchD_00101014_caseD_2;
    }
    pcVar8 = "[pd_auth]%s:%d verified value invalid %s\n";
    uVar10 = 0x129;
LAB_001012c4:
    __mca_log_err(pcVar8,"strategy_pd_auth_sysfs_store",uVar10,param_3);
    param_4 = 0xffffffffffffffea;
    goto switchD_00101014_caseD_2;
  case 10:
    __mca_log_info("[pd_auth]%s:%d set data_role: %s\n","strategy_pd_auth_sysfs_store",0x137,param_3
                  );
    iVar5 = strncmp(param_3,"ufp",3);
    if (iVar5 == 0) {
      local_b8 = 1;
    }
    else {
      iVar5 = strncmp(param_3,"dfp",3);
      if (iVar5 != 0) {
        param_4 = 0xffffffffffffffea;
        goto switchD_00101014_caseD_2;
      }
      local_b8 = 2;
    }
    pbVar11 = (byte *)&local_b8;
    uVar3 = 0;
    iVar5 = 4;
    iVar9 = 200;
  }
  protocol_class_pd_request_vdm_cmd(uVar3,iVar9,pbVar11,iVar5);
switchD_00101014_caseD_2:
  lVar18 = sp_el0;
  if (*(long *)(lVar18 + 0x620) != local_48) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return param_4;
}


/* ==== FUNC strategy_pd_auth_fail_report_dfx @ 0010136c size=168 ==== */

void strategy_pd_auth_fail_report_dfx(void)

{
  long lVar1;
  undefined4 uVar2;
  int local_34;
  int local_30 [2];
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  uVar2 = protocol_class_pd_get_port_num();
  local_30[1] = 0;
  local_34 = 0;
  local_30[0] = 0;
  platform_class_buckchg_ops_get_online(0,&local_34);
  if (local_34 != 0) {
    protocol_class_pd_get_adapter_svid(uVar2,local_30);
    if (local_30[0] == 0x2717) {
      protocol_class_pd_get_adapter_id(uVar2,local_30 + 1);
      mca_charge_mievent_report(0,local_30 + 1,1);
    }
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC init_module @ 001015bc size=44 ==== */

void init_module(void)

{
  __platform_driver_register(&strategy_pd_auth_driver,&__this_module);
  return;
}


/* ==== FUNC cleanup_module @ 001015ec size=36 ==== */

void cleanup_module(void)

{
  platform_driver_unregister(&strategy_pd_auth_driver);
  return;
}


/* THUNK __platform_driver_register @ 00103000 -> <EXTERNAL>::__platform_driver_register */
/* THUNK __mca_log_info @ 00103008 -> <EXTERNAL>::__mca_log_info */
/* THUNK __mca_log_err @ 00103010 -> <EXTERNAL>::__mca_log_err */
/* THUNK devm_kmalloc @ 00103018 -> <EXTERNAL>::devm_kmalloc */
/* THUNK mca_sysfs_init_attrs @ 00103020 -> <EXTERNAL>::mca_sysfs_init_attrs */
/* THUNK mca_sysfs_create_link_group @ 00103028 -> <EXTERNAL>::mca_sysfs_create_link_group */
/* THUNK protocol_class_pd_get_port_num @ 00103030 -> <EXTERNAL>::protocol_class_pd_get_port_num */
/* THUNK mca_sysfs_lookup_attr @ 00103038 -> <EXTERNAL>::mca_sysfs_lookup_attr */
/* THUNK protocol_class_pd_get_current_state @ 00103040 -> <EXTERNAL>::protocol_class_pd_get_current_state */
/* THUNK snprintf @ 00103048 -> <EXTERNAL>::snprintf */
/* THUNK protocol_class_pd_get_adapter_id @ 00103050 -> <EXTERNAL>::protocol_class_pd_get_adapter_id */
/* THUNK protocol_class_pd_get_product_vdo @ 00103058 -> <EXTERNAL>::protocol_class_pd_get_product_vdo */
/* THUNK protocol_class_pd_get_adapter_svid @ 00103060 -> <EXTERNAL>::protocol_class_pd_get_adapter_svid */
/* THUNK protocol_class_pd_get_verify_process @ 00103068 -> <EXTERNAL>::protocol_class_pd_get_verify_process */
/* THUNK protocol_class_pd_get_pd_verifed @ 00103070 -> <EXTERNAL>::protocol_class_pd_get_pd_verifed */
/* THUNK protocol_class_pd_get_power_role @ 00103078 -> <EXTERNAL>::protocol_class_pd_get_power_role */
/* THUNK protocol_class_pd_get_data_role @ 00103080 -> <EXTERNAL>::protocol_class_pd_get_data_role */
/* THUNK protocol_class_pd_get_vdm_cmd @ 00103088 -> <EXTERNAL>::protocol_class_pd_get_vdm_cmd */
/* THUNK fortify_panic @ 00103090 -> <EXTERNAL>::fortify_panic */
/* THUNK strnlen @ 00103098 -> <EXTERNAL>::strnlen */
/* THUNK protocol_class_pd_get_pdos @ 001030a0 -> <EXTERNAL>::protocol_class_pd_get_pdos */
/* THUNK sscanf @ 001030a8 -> <EXTERNAL>::sscanf */
/* THUNK protocol_class_pd_set_verify_process @ 001030b0 -> <EXTERNAL>::protocol_class_pd_set_verify_process */
/* THUNK mca_event_block_notify @ 001030b8 -> <EXTERNAL>::mca_event_block_notify */
/* THUNK protocol_class_pd_set_pd_verifed @ 001030c0 -> <EXTERNAL>::protocol_class_pd_set_pd_verifed */
/* THUNK strncmp @ 001030c8 -> <EXTERNAL>::strncmp */
/* THUNK protocol_class_pd_request_vdm_cmd @ 001030d0 -> <EXTERNAL>::protocol_class_pd_request_vdm_cmd */
/* THUNK platform_class_buckchg_ops_get_online @ 001030d8 -> <EXTERNAL>::platform_class_buckchg_ops_get_online */
/* THUNK mca_charge_mievent_report @ 001030e0 -> <EXTERNAL>::mca_charge_mievent_report */
/* THUNK mca_sysfs_remove_link_group @ 001030e8 -> <EXTERNAL>::mca_sysfs_remove_link_group */
/* THUNK platform_driver_unregister @ 001030f0 -> <EXTERNAL>::platform_driver_unregister */
/* THUNK memcpy @ 001030f8 -> <EXTERNAL>::memcpy */
/* THUNK __stack_chk_fail @ 00103100 -> <EXTERNAL>::__stack_chk_fail */
