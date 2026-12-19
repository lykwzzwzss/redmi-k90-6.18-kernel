/* ==== FUNC cp_debugfs_show @ 00103214 size=552 ==== */

long cp_debugfs_show(long *param_1,char *param_2)

{
  uint uVar1;
  ulong uVar2;
  ulong uVar3;
  size_t __n;
  undefined8 *puVar4;
  long lVar5;
  uint uVar6;
  int iVar7;
  int iVar8;
  size_t sVar9;
  size_t sVar10;
  char *pcVar11;
  long lVar12;
  uint uVar13;
  char acStack_2c8 [600];
  long local_70;
  
  lVar12 = sp_el0;
  local_70 = *(long *)(lVar12 + 0x620);
  lVar12 = *param_1;
  puVar4 = (undefined8 *)param_1[1];
  memset(acStack_2c8,0,600);
  if ((puVar4 == (undefined8 *)0x0) || (lVar12 == 0)) {
    __mca_log_err("[cp_sc8581]%s:%d null pointer show\n","cp_debugfs_show",0xbb);
LAB_0010339c:
    lVar12 = 0;
  }
  else {
    iVar8 = *(int *)(lVar12 + 0xc);
    if (iVar8 == 0) {
      pcVar11 = "%02x\n";
      iVar8 = reg_info_0;
    }
    else {
      if (iVar8 != 1) {
        if ((iVar8 == 2) && (0 < reg_info_1)) {
          iVar8 = 0;
          lVar12 = 0;
          uVar13 = 0;
          do {
            uVar1 = iVar8 + reg_info_0;
            uVar6 = i2c_smbus_read_byte_data(*puVar4,uVar1);
            if ((int)uVar6 < 0) {
              __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                             ,"cp_read_byte",0x4c,uVar1 & 0xff);
            }
            else {
              uVar13 = uVar6 & 0xff;
            }
            iVar7 = scnprintf(acStack_2c8,600,"%02x: %02x\n",iVar8 + reg_info_0,uVar13);
            sVar9 = strnlen(param_2,0xffffffffffffffff);
            sVar10 = strnlen(acStack_2c8,600);
            if (600 < sVar10) {
              fortify_panic("strnlen");
LAB_00103420:
              fortify_panic("__fortify_strlen");
LAB_0010342c:
              fortify_panic("strcat");
              goto LAB_00103438;
            }
            if (sVar10 == 600) goto LAB_00103420;
            uVar2 = sVar10 + sVar9;
            if (sVar9 != 0xffffffffffffffff) {
              uVar3 = uVar2;
              if (0xfffffffffffffffd < uVar2) {
                uVar3 = 0xfffffffffffffffe;
              }
              __n = -sVar9 - 2;
              if (uVar2 != 0xffffffffffffffff) {
                __n = sVar10;
              }
              memcpy(param_2 + sVar9,acStack_2c8,__n);
              param_2[uVar3] = '\0';
            }
            if (uVar2 == 0xffffffffffffffff) goto LAB_0010342c;
            iVar8 = iVar8 + 1;
            lVar12 = lVar12 + iVar7;
          } while (iVar8 < reg_info_1);
          goto LAB_001033d8;
        }
        goto LAB_0010339c;
      }
      pcVar11 = "%x\n";
      iVar8 = reg_info_1;
    }
    iVar8 = scnprintf(param_2,0x1000,pcVar11,iVar8);
    lVar12 = (long)iVar8;
  }
LAB_001033d8:
  lVar5 = sp_el0;
  if (*(long *)(lVar5 + 0x620) == local_70) {
    return lVar12;
  }
LAB_00103438:
                    /* WARNING: Subroutine does not return */
  __stack_chk_fail();
}


/* ==== FUNC cp_debugfs_show @ 00103440 size=552 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

long cp_debugfs_show(long *param_1,char *param_2)

{
  uint uVar1;
  ulong uVar2;
  ulong uVar3;
  size_t __n;
  undefined8 *puVar4;
  long lVar5;
  uint uVar6;
  int iVar7;
  int iVar8;
  size_t sVar9;
  size_t sVar10;
  char *pcVar11;
  long lVar12;
  uint uVar13;
  char acStack_2c8 [600];
  long local_70;
  
  lVar12 = sp_el0;
  local_70 = *(long *)(lVar12 + 0x620);
  lVar12 = *param_1;
  puVar4 = (undefined8 *)param_1[1];
  memset(acStack_2c8,0,600);
  if ((puVar4 == (undefined8 *)0x0) || (lVar12 == 0)) {
    __mca_log_err("[cp_sy6541]%s:%d null pointer show\n","cp_debugfs_show",0xba);
LAB_001035c8:
    lVar12 = 0;
  }
  else {
    iVar8 = *(int *)(lVar12 + 0xc);
    if (iVar8 == 0) {
      pcVar11 = "%02x\n";
      iVar8 = _reg_info_0;
    }
    else {
      if (iVar8 != 1) {
        if ((iVar8 == 2) && (0 < reg_info_1)) {
          iVar8 = 0;
          lVar12 = 0;
          uVar13 = 0;
          do {
            uVar1 = iVar8 + _reg_info_0;
            uVar6 = i2c_smbus_read_byte_data(*puVar4,uVar1);
            if ((int)uVar6 < 0) {
              __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                             ,"cp_read_byte",0x4b,uVar1 & 0xff);
            }
            else {
              uVar13 = uVar6 & 0xff;
            }
            iVar7 = scnprintf(acStack_2c8,600,"%02x: %02x\n",iVar8 + _reg_info_0,uVar13);
            sVar9 = strnlen(param_2,0xffffffffffffffff);
            sVar10 = strnlen(acStack_2c8,600);
            if (600 < sVar10) {
              fortify_panic("strnlen");
LAB_0010364c:
              fortify_panic("__fortify_strlen");
LAB_00103658:
              fortify_panic("strcat");
              goto LAB_00103664;
            }
            if (sVar10 == 600) goto LAB_0010364c;
            uVar2 = sVar10 + sVar9;
            if (sVar9 != 0xffffffffffffffff) {
              uVar3 = uVar2;
              if (0xfffffffffffffffd < uVar2) {
                uVar3 = 0xfffffffffffffffe;
              }
              __n = -sVar9 - 2;
              if (uVar2 != 0xffffffffffffffff) {
                __n = sVar10;
              }
              memcpy(param_2 + sVar9,acStack_2c8,__n);
              param_2[uVar3] = '\0';
            }
            if (uVar2 == 0xffffffffffffffff) goto LAB_00103658;
            iVar8 = iVar8 + 1;
            lVar12 = lVar12 + iVar7;
          } while (iVar8 < reg_info_1);
          goto LAB_00103604;
        }
        goto LAB_001035c8;
      }
      pcVar11 = "%x\n";
      iVar8 = reg_info_1;
    }
    iVar8 = scnprintf(param_2,0x1000,pcVar11,iVar8);
    lVar12 = (long)iVar8;
  }
LAB_00103604:
  lVar5 = sp_el0;
  if (*(long *)(lVar5 + 0x620) == local_70) {
    return lVar12;
  }
LAB_00103664:
                    /* WARNING: Subroutine does not return */
  __stack_chk_fail();
}


/* ==== FUNC cp_debugfs_store @ 0010366c size=320 ==== */

undefined8 cp_debugfs_store(long *param_1,undefined8 param_2,undefined8 param_3)

{
  bool bVar1;
  long lVar2;
  undefined8 *puVar3;
  undefined1 uVar4;
  int iVar5;
  int local_3c;
  long local_38;
  
  lVar2 = sp_el0;
  local_38 = *(long *)(lVar2 + 0x620);
  lVar2 = *param_1;
  puVar3 = (undefined8 *)param_1[1];
  local_3c = 0;
  if ((puVar3 == (undefined8 *)0x0) || (lVar2 == 0)) {
    __mca_log_err("[cp_sc8581]%s:%d null pointer store\n","cp_debugfs_store",0xdd);
  }
  else {
    iVar5 = kstrtoint(param_2,0x10,&local_3c);
    if (iVar5 == 0) {
      iVar5 = *(int *)(lVar2 + 0xc);
      if (iVar5 == 2) {
        uVar4 = (undefined1)reg_info_0;
        iVar5 = i2c_smbus_write_byte_data(*puVar3,(undefined1)reg_info_0,local_3c);
        if (iVar5 < 0) {
          __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                         ,"cp_write_byte",0x5b,uVar4,iVar5);
        }
      }
      else if (iVar5 == 1) {
        if (local_3c < 0x43) {
          bVar1 = reg_info_1 < 1;
          reg_info_1 = local_3c;
          if (bVar1) {
            reg_info_1 = 1;
          }
        }
        else {
          reg_info_1 = 0x42;
        }
      }
      else if (iVar5 == 0) {
        reg_info_0 = local_3c;
      }
    }
    else {
      param_3 = 0xffffffffffffffea;
    }
  }
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return param_3;
}


/* ==== FUNC cp_debugfs_store @ 001037b0 size=320 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 cp_debugfs_store(long *param_1,undefined8 param_2,undefined8 param_3)

{
  bool bVar1;
  long lVar2;
  undefined8 *puVar3;
  undefined1 uVar4;
  int iVar5;
  int local_3c;
  long local_38;
  
  lVar2 = sp_el0;
  local_38 = *(long *)(lVar2 + 0x620);
  lVar2 = *param_1;
  puVar3 = (undefined8 *)param_1[1];
  local_3c = 0;
  if ((puVar3 == (undefined8 *)0x0) || (lVar2 == 0)) {
    __mca_log_err("[cp_sy6541]%s:%d null pointer store\n","cp_debugfs_store",0xdd);
  }
  else {
    iVar5 = kstrtoint(param_2,0x10,&local_3c);
    if (iVar5 == 0) {
      iVar5 = *(int *)(lVar2 + 0xc);
      if (iVar5 == 2) {
        uVar4 = reg_info_0;
        iVar5 = i2c_smbus_write_byte_data(*puVar3,reg_info_0,local_3c);
        if (iVar5 < 0) {
          __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                         ,"cp_write_byte",0x59,uVar4,iVar5);
        }
      }
      else if (iVar5 == 1) {
        if (local_3c < 0x43) {
          bVar1 = reg_info_1 < 1;
          reg_info_1 = local_3c;
          if (bVar1) {
            reg_info_1 = 1;
          }
        }
        else {
          reg_info_1 = 0x42;
        }
      }
      else if (iVar5 == 0) {
        _reg_info_0 = local_3c;
      }
    }
    else {
      param_3 = 0xffffffffffffffea;
    }
  }
  lVar2 = sp_el0;
  if (*(long *)(lVar2 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return param_3;
}


/* ==== FUNC sc8581_probe @ 001038f4 size=2276 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

uint sc8581_probe(long param_1)

{
  int iVar1;
  uint uVar2;
  long *plVar3;
  int *piVar4;
  long *plVar5;
  undefined8 uVar6;
  char *pcVar7;
  undefined4 uVar8;
  undefined4 *puVar9;
  long lVar10;
  undefined8 local_40;
  long local_38;
  
  lVar10 = sp_el0;
  local_38 = *(long *)(lVar10 + 0x620);
  local_40 = 0;
  plVar3 = (long *)devm_kmalloc(param_1 + 0x20,0x1b0,0xdc0);
  if (plVar3 == (long *)0x0) {
    uVar2 = 0xfffffff4;
    goto LAB_00103c54;
  }
  piVar4 = (int *)mca_get_hwid_info();
  if (piVar4 == (int *)0x0) {
    __mca_log_err("[cp_sc8581]%s:%d get hwid info failed\n","mca_cp_is_en_buck_project_hwid",0x997);
LAB_001039a4:
    __mca_log_err("[cp_sc8581]%s:%d normal CP addr","sc8581_probe",0x9b4);
  }
  else {
    if ((*piVar4 != 3) || (piVar4[7] != 0x10004)) goto LAB_001039a4;
    __mca_log_err("[cp_sc8581]%s:%d adjust en buck CP addr","sc8581_probe",0x9b1);
    *(undefined2 *)(param_1 + 2) = 0x6f;
  }
  lVar10 = *(long *)(param_1 + 800);
  *plVar3 = param_1;
  plVar3[1] = param_1 + 0x20;
  *(long **)(param_1 + 0xb8) = plVar3;
  if (lVar10 == 0) {
    __mca_log_err("[cp_sc8581]%s:%d device tree info missing\n","sc8581_parse_dt",0x8ec);
LAB_00103c34:
    pcVar7 = "[cp_sc8581]%s:%d  %s failed to parse DTS\n";
    uVar6 = 0x9bc;
  }
  else {
    mca_parse_dts_u32(lVar10,"ic_role",(long)plVar3 + 0x114,0);
    uVar8 = 0x5d315b;
    if (*(int *)((long)plVar3 + 0x114) != 1) {
      uVar8 = 0x5d305b;
    }
    puVar9 = (undefined4 *)((long)plVar3 + 0xe1);
    *puVar9 = uVar8;
    iVar1 = of_get_named_gpio(lVar10,"cp-int",0);
    *(int *)(plVar3 + 0x34) = iVar1;
    if (iVar1 < 0) {
      pcVar7 = "[cp_sc8581]%s:%d %s failed to parse irq_gpio\n";
      uVar6 = 0x8fa;
LAB_00103c2c:
      __mca_log_err(pcVar7,"sc8581_parse_dt",uVar6,puVar9);
      goto LAB_00103c34;
    }
    iVar1 = of_get_named_gpio(lVar10,"cp-nlpm-gpio",0);
    *(int *)(plVar3 + 0x35) = iVar1;
    if (iVar1 < 0) {
      pcVar7 = "[cp_sc8581]%s:%d %s failed to parse  sc858_nlpm_gpio\n";
      uVar6 = 0x900;
      goto LAB_00103c2c;
    }
    mca_parse_dts_u32(lVar10,"bat-ovp-threshold",plVar3 + 0x13,0x1194);
    mca_parse_dts_u32(lVar10,"bat-ovp-alarm-threshold",(long)plVar3 + 0x9c,0x1130);
    mca_parse_dts_u32_array(lVar10,"bus-ovp-threshold",plVar3 + 0x16,3);
    __mca_log_info("[cp_sc8581]%s:%d %s bus_ovp [%d,%d,%d]\n","sc8581_parse_dt",0x907,puVar9,
                   (int)plVar3[0x16],*(undefined4 *)((long)plVar3 + 0xb4),(int)plVar3[0x17]);
    mca_parse_dts_u32_array(lVar10,"usb-ovp-threshold",(long)plVar3 + 0xbc,3);
    __mca_log_info("[cp_sc8581]%s:%d %s usb_ovp [%d,%d,%d]\n","sc8581_parse_dt",0x909,puVar9,
                   *(undefined4 *)((long)plVar3 + 0xbc),(int)plVar3[0x18],
                   *(undefined4 *)((long)plVar3 + 0xc4));
    mca_parse_dts_u32_array(lVar10,"bus-ocp-threshold",plVar3 + 0x19,3);
    __mca_log_info("[cp_sc8581]%s:%d %s bus_ocp [%d,%d,%d]\n","sc8581_parse_dt",0x90b,puVar9,
                   (int)plVar3[0x19],*(undefined4 *)((long)plVar3 + 0xcc),(int)plVar3[0x1a]);
    mca_parse_dts_u32(lVar10,"wpc-ovp-threshold",plVar3 + 0x14,22000);
    mca_parse_dts_u32(lVar10,"out-ovp-threshold",(long)plVar3 + 0xa4,5000);
    mca_parse_dts_u32(lVar10,"pmid2-uvp-threshold",plVar3 + 0x15,100);
    mca_parse_dts_u32(lVar10,"pmid2-ovp-threshold",(long)plVar3 + 0xac,600);
    lVar10 = of_find_property(lVar10,"support_reverse_quick_charge",0);
    *(bool *)((long)plVar3 + 0x1ae) = lVar10 != 0;
    if (*(int *)((long)plVar3 + 0x114) == 0) {
      plVar5 = (long *)plVar3[1];
      lVar10 = plVar5[0xe];
      if (lVar10 == 0) {
        lVar10 = *plVar5;
      }
      iVar1 = devm_gpio_request(plVar5,(int)plVar3[0x35],lVar10);
      if (iVar1 == 0) {
        uVar6 = gpio_to_desc((int)plVar3[0x35]);
        iVar1 = gpiod_direction_output_raw(uVar6,1);
        if (iVar1 != 0) {
          __mca_log_info("[cp_sc8581]%s:%d %s unable to set direction for nlpm gpio[%d]\n",
                         "sc8581_init_gpio",0x93e,puVar9,(int)plVar3[0x35]);
        }
        msleep(400);
      }
      else {
        __mca_log_info("[cp_sc8581]%s:%d %s unable to request nlpm gpio [%d]\n","sc8581_init_gpio",
                       0x93a,puVar9);
      }
    }
    uVar2 = is_sy6541_cp(plVar3);
    if (uVar2 == 0x46) {
      __mca_log_err("[cp_sc8581]%s:%d %s start sy6541 probe\n","sc8581_probe",0x9c3,puVar9);
      *(undefined4 *)((long)plVar3 + 0x104) = 5;
      uVar2 = sy6541_probe(plVar3);
      goto LAB_00103c54;
    }
    if ((int)uVar2 < 0) {
      __mca_log_err("[cp_sc8581]%s:%d %s failed to sy6541 cp\n","sc8581_probe",0x9c7,puVar9);
      mca_event_block_notify(3,0x23,0);
      goto LAB_00103c54;
    }
    uVar2 = i2c_smbus_read_byte_data(*plVar3,0x6e);
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x6e,uVar2);
      msleep(100);
      __mca_log_info("[cp_sc8581]%s:%d  %s failed to read device id, retry count = %d\n",
                     "cp_charge_detect_device",0x950,puVar9,1);
      uVar2 = i2c_smbus_read_byte_data(*plVar3,0x6e);
      if (-1 < (int)uVar2) goto LAB_00103e90;
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x6e,uVar2);
      msleep(100);
      __mca_log_info("[cp_sc8581]%s:%d  %s failed to read device id, retry count = %d\n",
                     "cp_charge_detect_device",0x950,puVar9,2);
      uVar2 = i2c_smbus_read_byte_data(*plVar3,0x6e);
      if (-1 < (int)uVar2) goto LAB_00103e90;
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x6e,uVar2);
      msleep(100);
      __mca_log_info("[cp_sc8581]%s:%d  %s failed to read device id, retry count = %d\n",
                     "cp_charge_detect_device",0x950,puVar9,3);
      uVar2 = i2c_smbus_read_byte_data(*plVar3,0x6e);
      if (-1 < (int)uVar2) goto LAB_00103e90;
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x6e,uVar2);
      msleep(100);
      __mca_log_info("[cp_sc8581]%s:%d  %s failed to read device id, retry count = %d\n",
                     "cp_charge_detect_device",0x950,puVar9,4);
      uVar2 = i2c_smbus_read_byte_data(*plVar3,0x6e);
      if (-1 < (int)uVar2) goto LAB_00103e90;
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x6e,uVar2);
      msleep(100);
      __mca_log_info("[cp_sc8581]%s:%d  %s failed to read device id, retry count = %d\n",
                     "cp_charge_detect_device",0x950,puVar9,5);
      __mca_log_info("[cp_sc8581]%s:%d %s failed to detect CP device. retry %d times\n",
                     "cp_charge_detect_device",0x956,puVar9,5);
LAB_00104020:
      pcVar7 = "[cp_sc8581]%s:%d %s failed to detect device\n";
      uVar6 = 0x9ce;
LAB_00104034:
      __mca_log_err(pcVar7,"sc8581_probe",uVar6,puVar9);
      mca_charge_mievent_report(0x3b,&local_40,2);
      goto LAB_00103c54;
    }
LAB_00103e90:
    uVar2 = uVar2 & 0xff;
    __mca_log_info("[cp_sc8581]%s:%d %s sucess read device id = %x\n","cp_charge_detect_device",
                   0x95a,puVar9,uVar2);
    if (uVar2 == 0x61) {
      uVar8 = 1;
    }
    else if (uVar2 == 0x85) {
      uVar8 = 3;
    }
    else {
      if (uVar2 != 0x81) {
        __mca_log_info("[cp_sc8581]%s:%d %s device_id is invalid\n","cp_charge_detect_device",0x962,
                       puVar9);
        uVar2 = 0xffffffff;
        goto LAB_00104020;
      }
      uVar8 = 2;
    }
    *(undefined4 *)((long)plVar3 + 0x104) = uVar8;
    plVar3[0x23] = 0xfffffffe0;
    plVar3[0x24] = (long)(plVar3 + 0x24);
    plVar3[0x25] = (long)(plVar3 + 0x24);
    plVar3[0x26] = (long)sc8581_irq_handler;
    init_timer_key(plVar3 + 0x29,&delayed_work_timer_fn,0x200000,0,0);
    plVar5 = (long *)plVar3[1];
    lVar10 = plVar5[0xe];
    if (lVar10 == 0) {
      lVar10 = *plVar5;
    }
    iVar1 = devm_gpio_request(plVar5,(int)plVar3[0x34],lVar10);
    if (iVar1 < 0) {
      pcVar7 = "[cp_sc8581]%s:%d  %s failed to master request gpio\n";
      uVar6 = 0x91a;
    }
    else {
      gpio_to_desc((int)plVar3[0x34]);
      uVar6 = gpiod_to_irq();
      *(int *)((long)plVar3 + 0x1a4) = (int)uVar6;
      if ((int)plVar3[0x34] < 0) {
        pcVar7 = "[cp_sc8581]%s:%d %s failed to master get gpio_irq\n";
        uVar6 = 0x920;
      }
      else {
        lVar10 = ((long *)plVar3[1])[0xe];
        if (lVar10 == 0) {
          lVar10 = *(long *)plVar3[1];
        }
        iVar1 = request_threaded_irq(uVar6,sc8581_int_isr,0,0x2002,lVar10,plVar3);
        if (-1 < iVar1) {
          irq_set_irq_wake(*(undefined4 *)((long)plVar3 + 0x1a4),1);
          uVar2 = sc8581_init_device(plVar3);
          if (uVar2 == 0) {
            queue_delayed_work_on(0x20,_system_wq,plVar3 + 0x23,0);
            *(undefined2 *)((long)plVar3 + 0x1ac) = 0x101;
            reg_info_0 = 0;
            pcVar7 = "sc85xx_01";
            if (*(int *)((long)plVar3 + 0x114) != 1) {
              pcVar7 = "sc85xx_00";
            }
            *(undefined1 *)(plVar3 + 0x1c) = 1;
            reg_info_1 = 1;
            mca_debugfs_create_group(pcVar7,&cp_debugfs_field_tbl,3,plVar3);
            platform_class_cp_register_ops
                      (*(undefined4 *)((long)plVar3 + 0x114),&sc8581_chg_ops,plVar3);
            mca_log_charge_log_register(5,&g_sc8581_log_ops,plVar3);
            lVar10 = plVar3[1];
            device_set_wakeup_capable(lVar10,1);
            device_wakeup_enable(lVar10);
            __mca_log_err("[cp_sc8581]%s:%d %s probe success %d\n","sc8581_probe",0x9f2,puVar9,0);
            goto LAB_00103c54;
          }
          pcVar7 = "[cp_sc8581]%s:%d %s failed to init sc8581\n";
          uVar6 = 0x9dc;
          goto LAB_00104034;
        }
        pcVar7 = "[cp_sc8581]%s:%d %s failed to master request irq\n";
        uVar6 = 0x928;
      }
    }
    __mca_log_info(pcVar7,"sc8581_register_irq",uVar6,puVar9);
    pcVar7 = "[cp_sc8581]%s:%d %s failed to int irq\n";
    uVar6 = 0x9d6;
  }
  __mca_log_err(pcVar7,"sc8581_probe",uVar6,(long)plVar3 + 0xe1);
  uVar2 = 0xffffffff;
LAB_00103c54:
  lVar10 = sp_el0;
  if (*(long *)(lVar10 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar2;
}


/* ==== FUNC sc8581_remove @ 001041dc size=208 ==== */

void sc8581_remove(long param_1)

{
  int iVar1;
  uint uVar2;
  undefined8 *puVar3;
  undefined8 uVar4;
  
  puVar3 = *(undefined8 **)(param_1 + 0xb8);
  if (*(int *)((long)puVar3 + 0x104) == 5) {
    iVar1 = sy_cp_enable_adc(puVar3,0);
    if (iVar1 != 0) {
      __mca_log_err("[cp_sc8581]%s:%d %s failed to disable ADC\n","sc8581_remove",0xa2e,
                    (long)puVar3 + 0xe1);
    }
  }
  else {
    uVar4 = *puVar3;
    uVar2 = i2c_smbus_read_byte_data(uVar4,0x15);
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x15);
      uVar2 = 0;
    }
    else {
      uVar2 = uVar2 & 0x7f;
    }
    iVar1 = i2c_smbus_write_byte_data(uVar4,0x15,uVar2);
    if (iVar1 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x15,iVar1);
    }
  }
  return;
}


/* ==== FUNC sc8581_shutdown @ 001042b0 size=264 ==== */

void sc8581_shutdown(long param_1)

{
  int iVar1;
  uint uVar2;
  int iVar3;
  undefined8 uVar4;
  undefined8 *puVar5;
  
  puVar5 = *(undefined8 **)(param_1 + 0xb8);
  if (*(int *)((long)puVar5 + 0x104) == 5) {
    iVar1 = sy_cp_enable_adc(puVar5,0);
  }
  else {
    uVar4 = *puVar5;
    uVar2 = i2c_smbus_read_byte_data(uVar4,0x15);
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x15);
      uVar2 = 0;
    }
    else {
      uVar2 = uVar2 & 0x7f;
    }
    iVar1 = i2c_smbus_write_byte_data(uVar4,0x15,uVar2);
    if (iVar1 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x15,iVar1);
    }
    iVar1 = 0;
  }
  uVar4 = gpio_to_desc(*(undefined4 *)(puVar5 + 0x35));
  iVar3 = gpiod_direction_output_raw(uVar4,0);
  if (iVar3 != 0 || iVar1 != 0) {
    __mca_log_err("[cp_sc8581]%s:%d %s unable to reset adc and nlpm fail\n","sc8581_shutdown",0xa3d,
                  (long)puVar5 + 0xe1);
  }
  __mca_log_info("[cp_sc8581]%s:%d %s sc8581 shutdown!\n","sc8581_shutdown",0xa3f,
                 (long)puVar5 + 0xe1);
  return;
}


/* ==== FUNC sc8581_irq_handler @ 001043bc size=208 ==== */

void sc8581_irq_handler(long param_1)

{
  uint uVar1;
  undefined8 uVar2;
  byte bVar3;
  
  uVar1 = i2c_smbus_read_byte_data(*(undefined8 *)(param_1 + -0x118),0x10);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x10);
    if (sc8581_irq_handler_last_usb_present == 0) goto LAB_0010444c;
LAB_00104434:
    bVar3 = 0;
    uVar2 = 0x16;
  }
  else {
    if ((uVar1 & 1) == (uint)sc8581_irq_handler_last_usb_present) goto LAB_0010444c;
    if ((uVar1 & 1) == 0) goto LAB_00104434;
    bVar3 = 1;
    uVar2 = 0x15;
  }
  mca_event_block_notify(3,uVar2,0);
  sc8581_irq_handler_last_usb_present = bVar3;
LAB_0010444c:
  __mca_log_info("[cp_sc8581]%s:%d %s handler\n","sc8581_irq_handler",0x8d5,param_1 + -0x37);
  if (*(char *)(param_1 + 0x95) != '\0') {
    sc8581_dump_important_regs((undefined8 *)(param_1 + -0x118));
  }
  return;
}


/* ==== FUNC sc8581_init_device @ 0010448c size=2820 ==== */

uint sc8581_init_device(undefined8 *param_1)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  int iVar4;
  uint uVar5;
  uint uVar6;
  char *pcVar7;
  char *pcVar8;
  undefined8 uVar9;
  
  uVar9 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar9,0xe);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xe);
    uVar1 = 8;
  }
  else {
    uVar1 = uVar1 | 8;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar9,0xe,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xe,iVar2);
  }
  uVar9 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar9,0xe);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xe);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar9,0xe,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xe,iVar2);
  }
  uVar1 = 0;
  iVar2 = 5;
  do {
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0xb);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xb);
      uVar3 = 0x38;
    }
    else {
      uVar3 = uVar3 | 0x38;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0xb,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0xb,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0xd);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xd);
      uVar3 = 0x28;
    }
    else {
      uVar3 = uVar3 & 0xffffffc0 | uVar3 & 7 | 0x28;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0xd,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0xd,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,7);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,7);
      uVar3 = 0x10;
    }
    else {
      uVar3 = uVar3 & 0xffffffcf | 0x10;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,7,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,7,iVar4);
    }
    if (*(int *)((long)param_1 + 0x104) != 3) {
      uVar9 = *param_1;
      uVar3 = i2c_smbus_read_byte_data(uVar9,0x7c);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0x7c);
        uVar3 = 8;
      }
      else {
        uVar3 = uVar3 | 8;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0x7c,uVar3);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0x7c,iVar4);
      }
      uVar9 = *param_1;
      uVar3 = i2c_smbus_read_byte_data(uVar9,0xe);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0xe);
        uVar3 = 0;
      }
      else {
        uVar3 = uVar3 & 0xffffffef;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0xe,uVar3);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0xe,iVar4);
      }
      uVar9 = *param_1;
      uVar3 = i2c_smbus_read_byte_data(uVar9,0x70);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0x70);
        uVar3 = 0;
      }
      else {
        uVar3 = uVar3 & 0xfffffff7;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0x70,uVar3);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0x70,iVar4);
      }
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0xc);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xc);
      uVar3 = 3;
    }
    else {
      uVar3 = uVar3 | 3;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0xc,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0xc,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,3);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,3);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0x7f;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,3,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,3,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x15);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x15);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0xffffffbf;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x15,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x15,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x15);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x15);
      uVar3 = 0;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x15,uVar3 & 0xfffffffe);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x15,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x16);
      uVar3 = 0;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3 & 0x7f);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x16,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x16);
      uVar3 = 0;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3 & 0xffffffbf);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x16,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x16);
      uVar3 = 0;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3 & 0xffffffdf);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x16,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x16);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0xffffffef;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x16,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x16);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0xfffffff7;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x16,iVar4);
    }
    if (*(int *)((long)param_1 + 0x104) != 3) {
      uVar9 = *param_1;
      uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0x16);
        uVar3 = 0;
      }
      else {
        uVar3 = uVar3 & 0xfffffffb;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0x16,iVar4);
      }
      uVar9 = *param_1;
      uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0x16);
        uVar3 = 0;
      }
      else {
        uVar3 = uVar3 & 0xfffffffd;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0x16,iVar4);
      }
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x16);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x16);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0xfffffffe;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x16,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x16,iVar4);
    }
    uVar9 = *param_1;
    uVar3 = i2c_smbus_read_byte_data(uVar9,0x15);
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x15);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0x7f;
    }
    iVar4 = i2c_smbus_write_byte_data(uVar9,0x15,uVar3);
    if (iVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x15,iVar4);
    }
    uVar3 = i2c_smbus_read_byte_data(*param_1,0x6c);
    if ((int)uVar3 < 0) {
      pcVar7 = "[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n";
      pcVar8 = "cp_read_byte";
      uVar9 = 0x4c;
LAB_00104d70:
      __mca_log_info(pcVar7,pcVar8,uVar9,0x6c,uVar3);
      pcVar7 = "[cp_sc8581]%s:%d  %s failed to set alarm mask:%d\n";
      uVar9 = 0x677;
LAB_00104dd4:
      __mca_log_info(pcVar7,"sc8581_init_int_src",uVar9,(long)param_1 + 0xe1,uVar3);
    }
    else {
      uVar3 = i2c_smbus_write_byte_data(*param_1,0x6c,uVar3);
      if ((int)uVar3 < 0) {
        pcVar7 = "[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n";
        pcVar8 = "cp_write_byte";
        uVar9 = 0x5b;
        goto LAB_00104d70;
      }
      uVar3 = i2c_smbus_read_byte_data(*param_1,0x6d);
      if ((int)uVar3 < 0) {
        pcVar7 = "[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n";
        pcVar8 = "cp_read_byte";
        uVar9 = 0x4c;
LAB_00104db4:
        __mca_log_info(pcVar7,pcVar8,uVar9,0x6d,uVar3);
        pcVar7 = "[cp_sc8581]%s:%d %s failed to set alarm mask:%d\n";
        uVar9 = 0x67c;
        goto LAB_00104dd4;
      }
      uVar3 = i2c_smbus_write_byte_data(*param_1,0x6d,uVar3);
      if ((int)uVar3 < 0) {
        pcVar7 = "[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n";
        pcVar8 = "cp_write_byte";
        uVar9 = 0x5b;
        goto LAB_00104db4;
      }
      uVar3 = 0;
    }
    uVar5 = sc8581_set_operation_mode(param_1,1);
    if (*(int *)((long)param_1 + 0x104) == 2) {
      uVar9 = *param_1;
      uVar6 = i2c_smbus_read_byte_data(uVar9,0xf);
      if ((int)uVar6 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0xf);
        uVar6 = 0x20;
      }
      else {
        uVar6 = uVar6 | 0x20;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0xf,uVar6);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0xf,iVar4);
      }
      uVar9 = *param_1;
      uVar6 = i2c_smbus_read_byte_data(uVar9,0x7c);
      if ((int)uVar6 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0x7c);
        uVar6 = 1;
      }
      else {
        uVar6 = uVar6 | 1;
      }
      iVar4 = i2c_smbus_write_byte_data(uVar9,0x7c,uVar6);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0x7c,iVar4);
      }
      if (*(int *)((long)param_1 + 0x104) != 3) goto LAB_00104f14;
LAB_00104e04:
      *(undefined8 *)((long)param_1 + 0xd4) = 0xb400000438;
      *(undefined4 *)((long)param_1 + 0xdc) = 0x3c;
      iVar4 = i2c_smbus_write_byte_data(*param_1,0x42,0x82);
      if (iVar4 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x5b,0x42,iVar4);
      }
    }
    else {
      if (*(int *)((long)param_1 + 0x104) == 3) goto LAB_00104e04;
LAB_00104f14:
      *(undefined8 *)((long)param_1 + 0xd4) = 0x12c00000433;
      *(undefined4 *)((long)param_1 + 0xdc) = 0x19;
    }
    uVar1 = uVar3 | uVar1 | uVar5;
    sc8581_set_fsw(param_1,600);
    if (-1 < (int)uVar1) {
      __mca_log_err("[cp_sc8581]%s:%d %s success to init CP device\n","sc8581_init_device",0x6dc,
                    (long)param_1 + 0xe1);
      return uVar1;
    }
    iVar2 = iVar2 + -1;
    if (iVar2 == 0) {
      return uVar1;
    }
  } while( true );
}


/* ==== FUNC sc8581_dump_important_regs @ 00104f90 size=2160 ==== */

/* WARNING: Type propagation algorithm not settling */

void sc8581_dump_important_regs(long *param_1)

{
  uint uVar1;
  int iVar2;
  long lVar3;
  uint uVar4;
  uint uVar5;
  uint uVar6;
  uint uVar7;
  uint uVar8;
  ulong uVar9;
  uint uVar10;
  byte bVar11;
  uint uVar12;
  undefined8 local_8c;
  uint local_84;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  long local_68;
  
  lVar3 = sp_el0;
  local_68 = *(long *)(lVar3 + 0x620);
  local_80 = 0;
  local_78 = 0;
  if (*param_1 == 0) {
    __mca_log_err("[cp_sc8581]%s:%d null pointer read\n","cp_read_i2c_block_data",0x88);
LAB_00105150:
    __mca_log_err("[cp_sc8581]%s:%d dump registers failed, base_addr: 0x%02X\n",
                  "sc8581_dump_important_regs",0x639,0);
    local_8c = 0;
    uVar10 = 0;
    uVar4 = 0;
    local_84 = 0;
    bVar11 = 0;
    uVar12 = 0;
    uVar7 = 0;
    uVar9 = 0;
  }
  else {
    iVar2 = i2c_smbus_read_i2c_block_data(*param_1,0,0x10,&local_80);
    if (iVar2 < 0) {
      __mca_log_err("[cp_sc8581]%s:%d I2C SMBus read failed, ret=%d\n","cp_read_i2c_block_data",0x8e
                    ,iVar2);
      goto LAB_00105150;
    }
    uVar10 = (uint)local_80._4_1_;
    uVar4 = (uint)local_80._6_1_;
    bVar11 = local_80._7_1_;
    uVar12 = (uint)(byte)local_78;
    uVar7 = (uint)local_78._1_1_;
    uVar9 = local_78 >> 0x10 & 0xff;
    local_84 = (uint)local_80._3_1_;
    local_8c = (ulong)CONCAT14(local_80._2_1_,(uint)local_80._1_1_);
    __mca_log_info("[cp_sc8581]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sc8581_dump_important_regs",0x642,(long)param_1 + 0xe1,0,local_80 & 0xff,1,
                   local_80._1_1_,2,local_80._2_1_,3,local_84,4,local_80._4_1_,5,local_80._5_1_,6,
                   local_80._6_1_,7,local_80._7_1_);
    __mca_log_info("[cp_sc8581]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sc8581_dump_important_regs",0x642,(long)param_1 + 0xe1,8,local_78 & 0xff,9,
                   local_78._1_1_,10,local_78._2_1_,0xb,local_78._3_1_,0xc,local_78._4_1_,0xd,
                   local_78._5_1_,0xe,local_78._6_1_,0xf,local_78._7_1_);
  }
  if ((local_78._3_1_ >> 3 & 1) != *(byte *)((long)param_1 + 0x1ac)) {
    __mca_log_info("[cp_sc8581]%s:%d set cp ovpgate not effective, repeat set ovpgate\n",
                   "sc8581_dump_important_regs",0x647);
    sc8581_enable_ovpgate(param_1,*(undefined1 *)((long)param_1 + 0x1ac));
  }
  uVar8 = (uint)uVar9;
  if (*param_1 == 0) {
    __mca_log_err("[cp_sc8581]%s:%d null pointer read\n","cp_read_i2c_block_data",0x88);
LAB_0010535c:
    __mca_log_err("[cp_sc8581]%s:%d dump registers failed, base_addr: 0x%02X\n",
                  "sc8581_dump_important_regs",0x64e,0x10);
    uVar5 = 0;
    uVar6 = 0;
    lVar3 = *param_1;
    uVar1 = 0;
    if (lVar3 == 0) goto LAB_00105308;
LAB_00105388:
    uVar5 = uVar1;
    iVar2 = i2c_smbus_read_i2c_block_data(lVar3,0x6e,4,&local_80);
    if (iVar2 < 0) {
      __mca_log_err("[cp_sc8581]%s:%d I2C SMBus read failed, ret=%d\n","cp_read_i2c_block_data",0x8e
                    ,iVar2);
      goto LAB_0010540c;
    }
    __mca_log_info("[cp_sc8581]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sc8581_dump_important_regs",0x665,(long)param_1 + 0xe1,0x6e,local_80 & 0xff,
                   0x6f,local_80._1_1_,0x70,local_80._2_1_,0x71,local_80._3_1_);
  }
  else {
    iVar2 = i2c_smbus_read_i2c_block_data(*param_1,0x10,0x10,&local_80);
    if (iVar2 < 0) {
      __mca_log_err("[cp_sc8581]%s:%d I2C SMBus read failed, ret=%d\n","cp_read_i2c_block_data",0x8e
                    ,iVar2);
      goto LAB_0010535c;
    }
    uVar5 = (uint)(byte)local_80;
    uVar6 = (uint)local_80._3_1_;
    __mca_log_info("[cp_sc8581]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sc8581_dump_important_regs",0x659,(long)param_1 + 0xe1,0x10,local_80 & 0xff,
                   0x11,local_80._1_1_,0x12,local_80._2_1_,0x13,local_80._3_1_,0x14,local_80._4_1_,
                   0x15,local_80._5_1_,0x16,local_80._6_1_,0x17,local_80._7_1_);
    __mca_log_info("[cp_sc8581]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sc8581_dump_important_regs",0x659,(long)param_1 + 0xe1,0x18,local_78 & 0xff,
                   0x19,local_78._1_1_,0x1a,local_78._2_1_,0x1b,local_78._3_1_,0x1c,local_78._4_1_,
                   0x1d,local_78._5_1_,0x1e,local_78._6_1_,0x1f,local_78._7_1_);
    lVar3 = *param_1;
    uVar1 = uVar5;
    if (lVar3 != 0) goto LAB_00105388;
LAB_00105308:
    __mca_log_err("[cp_sc8581]%s:%d null pointer read\n","cp_read_i2c_block_data",0x88);
LAB_0010540c:
    __mca_log_err("[cp_sc8581]%s:%d dump registers failed, base_addr: 0x%02X\n",
                  "sc8581_dump_important_regs",0x660,0x6e);
  }
  if ((uVar8 >> 1 & 1) != 0) goto LAB_00105630;
  lVar3 = (long)param_1 + 0xe1;
  __mca_log_info("[cp_sc8581]%s:%d %s cp switching stop, enter abnormal charging judge\n",
                 "sc8581_dump_important_regs",0x66a,lVar3);
  local_70 = 0;
  if ((uVar5 >> 3 & 1) == 0) {
    __mca_log_info("[cp_sc8581]%s:%d VOUT UVLO\n","sc8581_abnormal_charging_judge",0x5da);
    mca_event_block_notify(3,0x21,0);
  }
  if (((uVar5 ^ 0xffffffff) & 0x3f) == 0) {
    if ((uVar8 >> 3 & 1) != 0) goto LAB_001054e4;
LAB_0010548c:
    if ((uVar8 >> 4 & 1) != 0) goto LAB_00105504;
LAB_00105490:
    if ((uVar9 & 1) != 0) goto LAB_00105524;
LAB_00105494:
    if (sc8581_abnormal_charging_judge_cp_cboot_short != 0) {
      __mca_log_info("[cp_sc8581]%s:%d %s CBOOT SHORT/OPEN 000\n","sc8581_abnormal_charging_judge",
                     0x5ee,lVar3);
      sc8581_abnormal_charging_judge_cp_cboot_short = 0;
      goto LAB_00105550;
    }
  }
  else {
    __mca_log_info("[cp_sc8581]%s:%d %s VIN have problem\n","sc8581_abnormal_charging_judge",0x5df,
                   lVar3);
    if ((uVar8 >> 3 & 1) == 0) goto LAB_0010548c;
LAB_001054e4:
    __mca_log_info("[cp_sc8581]%s:%d %s VBUS_ERRORHI_STAT\n","sc8581_abnormal_charging_judge",0x5e2,
                   lVar3);
    if ((uVar8 >> 4 & 1) == 0) goto LAB_00105490;
LAB_00105504:
    __mca_log_info("[cp_sc8581]%s:%d %sVBUS_ERRORLO_STAT\n","sc8581_abnormal_charging_judge",0x5e5,
                   lVar3);
    if ((uVar9 & 1) == 0) goto LAB_00105494;
LAB_00105524:
    __mca_log_info("[cp_sc8581]%s:%d %s CBOOT SHORT/OPEN 111\n","sc8581_abnormal_charging_judge",
                   0x5e8,lVar3);
    if (sc8581_abnormal_charging_judge_cp_cboot_short == 0) {
      sc8581_abnormal_charging_judge_cp_cboot_short = 1;
LAB_00105550:
      mca_event_block_notify(3,0x20);
    }
  }
  if (((uint)local_8c >> 5 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s VBAT_OVP\n","sc8581_abnormal_charging_judge",0x5f4,lVar3);
    mca_event_block_notify(3,0x18,0);
  }
  if (((local_8c._4_4_ >> 4 & 1) != 0) && (*(int *)((long)param_1 + 0x104) != 3)) {
    __mca_log_info("[cp_sc8581]%s:%d %s IBAT_OCP\n","sc8581_abnormal_charging_judge",0x5fa,lVar3);
    mca_event_block_notify(3,0x1d,0);
  }
  if ((local_84 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s VUSB_OVP\n","sc8581_abnormal_charging_judge",0x600,lVar3);
    mca_event_block_notify(3,0x17,0);
  }
  if ((uVar10 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s VWPC_OVP\n","sc8581_abnormal_charging_judge",0x605,lVar3);
    mca_event_block_notify(3,0x1a,0);
  }
  if ((uVar4 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s IBUS_OCP\n","sc8581_abnormal_charging_judge",0x60a,lVar3);
    mca_event_block_notify(3,0x1e,0);
  }
  if ((bVar11 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s IBUS_UCP\n","sc8581_abnormal_charging_judge",0x60f,lVar3);
    mca_event_block_notify(3,0x1f,0);
  }
  if ((uVar12 >> 3 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s PMID2OUT_OVP\n","sc8581_abnormal_charging_judge",0x614,lVar3
                  );
    mca_event_block_notify(3,0x1b,0);
  }
  if ((uVar7 >> 3 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s PMID2OUT_UVP\n","sc8581_abnormal_charging_judge",0x618,lVar3
                  );
    mca_event_block_notify(3,0x1c,0);
  }
  if (uVar8 >> 7 != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s POR_FLAG\n","sc8581_abnormal_charging_judge",0x61d,lVar3);
    mca_event_block_notify(3,0x22,0);
  }
  if ((uVar6 >> 6 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s TSHUT\n","sc8581_abnormal_charging_judge",0x622,lVar3);
    cp_get_adc_data(param_1,8,&local_70);
    mca_event_block_notify(3,0x24,&local_70);
  }
  if ((uVar6 >> 1 & 1) != 0) {
    __mca_log_info("[cp_sc8581]%s:%d %s vbus ovp\n","sc8581_abnormal_charging_judge",0x628,lVar3);
    mca_event_block_notify(3,0x19,0);
  }
LAB_00105630:
  lVar3 = sp_el0;
  if (*(long *)(lVar3 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC sc8581_enable_ovpgate @ 00105800 size=536 ==== */

void sc8581_enable_ovpgate(undefined8 *param_1,byte param_2)

{
  byte bVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  int iVar5;
  uint uVar6;
  undefined8 uVar7;
  
  *(byte *)((long)param_1 + 0x1ac) = param_2;
  if (*(char *)((long)param_1 + 0x1ad) == '\0') {
    msleep(0x1e);
  }
  uVar7 = *param_1;
  uVar6 = 8;
  if ((param_2 & 1) == 0) {
    uVar6 = 0;
  }
  uVar2 = i2c_smbus_read_byte_data(uVar7,0xb);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xb);
    uVar2 = 0;
  }
  else {
    uVar2 = uVar2 & 0xfffffff7;
  }
  iVar3 = i2c_smbus_write_byte_data(uVar7,0xb,uVar2 | uVar6);
  if (iVar3 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xb,iVar3);
  }
  iVar3 = 0;
  uVar2 = 1;
  do {
    uVar4 = i2c_smbus_read_byte_data(*param_1,0xb);
    if ((int)uVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xb);
      bVar1 = *(byte *)((long)param_1 + 0x1ac);
    }
    else {
      uVar2 = uVar4 >> 3 & 1;
      bVar1 = *(byte *)((long)param_1 + 0x1ac);
      if (bVar1 == uVar2) break;
    }
    __mca_log_info("[cp_sc8581]%s:%d %s count %d, ovpgate_en %d, penable %d\n",
                   "sc8581_enable_ovpgate",0x43a,(long)param_1 + 0xe1,iVar3,bVar1,uVar2);
    uVar7 = *param_1;
    uVar4 = i2c_smbus_read_byte_data(uVar7,0xb);
    if ((int)uVar4 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xb);
      uVar4 = 0;
    }
    iVar5 = i2c_smbus_write_byte_data(uVar7,0xb,uVar4 & 0xfffffff7 | uVar6);
    if (iVar5 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0xb,iVar5);
    }
    msleep(10);
    iVar3 = iVar3 + 1;
  } while (iVar3 != 10);
  __mca_log_err("[cp_sc8581]%s:%d %s enable %d\n","sc8581_enable_ovpgate",0x440,(long)param_1 + 0xe1
                ,param_2 & 1);
  return;
}


/* ==== FUNC cp_get_adc_data @ 00105a18 size=636 ==== */

uint cp_get_adc_data(undefined8 *param_1,int param_2,uint *param_3)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  
  __mca_log_info("[cp_sc8581]%s:%d adc channel = %d","sc8581_get_adc_data",0x32b,param_2);
  uVar1 = i2c_smbus_read_byte_data(*param_1,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xff;
  }
  __mca_log_info("[cp_sc8581]%s:%d SC8581_REG_15 = %d","sc8581_get_adc_data",0x32d,uVar1);
  uVar2 = i2c_smbus_read_byte_data(*param_1,0x16);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x16);
  }
  else {
    uVar1 = uVar2 & 0xff;
  }
  __mca_log_info("[cp_sc8581]%s:%d SC8581_REG_16 = %d","sc8581_get_adc_data",0x32f,uVar1);
  uVar1 = param_2 * 2 + 0x17;
  uVar2 = i2c_smbus_read_word_data(*param_1,uVar1);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read word fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_word",0x31,uVar1 & 0xff,uVar2);
    __mca_log_info("[cp_sc8581]%s:%d adc read error","sc8581_get_adc_data",0x333);
    __mca_log_info("[cp_sc8581]%s:%d  %s failed get ADC value\n","cp_get_adc_data",0x6eb,
                   (long)param_1 + 0xe1);
    return uVar2;
  }
  uVar1 = ((uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8) & 0xffff;
  switch(param_2) {
  case 0:
    if (*(int *)((long)param_1 + 0x104) == 3) {
      uVar1 = (uVar1 * 0x753) / 1000;
    }
    else {
      uVar1 = (uVar1 * 0x3d09) / 10000;
    }
    break;
  case 1:
  case 2:
  case 3:
    iVar3 = 0x271;
    goto LAB_00105bb0;
  case 4:
  case 5:
    iVar3 = 0x7d;
LAB_00105bb0:
    uVar1 = (uVar1 * iVar3) / 100;
    break;
  case 6:
    uVar1 = (uVar1 * 0xc35) / 1000;
    break;
  case 7:
    uVar1 = (uVar1 * 0x2626) / 100000;
    break;
  case 8:
    uVar1 = uVar1 >> 1;
  }
  *param_3 = uVar1 & 0xffff;
  __mca_log_debug("[cp_sc8581]%s:%d %s channel %d adc %x, result: %d\n","sc8581_get_adc_data",0x35d,
                  (long)param_1 + 0xe1,param_2,uVar2 & 0xffff);
  return 0;
}


/* ==== FUNC cp_get_adc_data @ 00105c94 size=592 ==== */

uint cp_get_adc_data(undefined8 *param_1,int param_2,uint *param_3)

{
  uint uVar1;
  uint uVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_1,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xff;
  }
  __mca_log_info("[cp_sy6541]%s:%d SY6541_REG_15 = %d","sy6541_get_adc_data",0x229,uVar1);
  uVar2 = i2c_smbus_read_byte_data(*param_1,0x16);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
  }
  else {
    uVar1 = uVar2 & 0xff;
  }
  __mca_log_info("[cp_sy6541]%s:%d SY6541_REG_16 = %d","sy6541_get_adc_data",0x22b,uVar1);
  uVar1 = param_2 * 2 + 0x17;
  uVar2 = i2c_smbus_read_word_data(*param_1,uVar1);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read word fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_word",0x2e,uVar1 & 0xff,uVar2);
    __mca_log_info("[cp_sy6541]%s:%d adc read error","sy6541_get_adc_data",0x22f);
    __mca_log_info("[cp_sy6541]%s:%d  %s failed get ADC value\n","cp_get_adc_data",0x504,
                   (long)param_1 + 0xe1);
  }
  else {
    __mca_log_info("[cp_sy6541]%s:%d adc channel = %d, val = 0x%04x","sy6541_get_adc_data",0x232,
                   param_2,uVar2 & 0xffff);
    uVar1 = ((uVar2 & 0xff00ff00) >> 8 | (uVar2 & 0xff00ff) << 8) & 0xffff;
    switch(param_2) {
    case 0:
      uVar1 = (uVar1 * 0x2dc) / 1000;
      break;
    case 1:
    case 2:
    case 3:
      uVar1 = (uVar1 * 0x2dc6) / 10000;
      break;
    case 4:
    case 5:
      uVar1 = (uVar1 * 0x16) / 100;
      break;
    case 8:
      uVar1 = (uVar1 * 0x1ef) / 1000 - 0x28;
    }
    *param_3 = uVar1 & 0xffff;
    __mca_log_debug("[cp_sy6541]%s:%d %s channel %d adc %x, result: %d\n","sy6541_get_adc_data",
                    0x24f,(long)param_1 + 0xe1,param_2,uVar2 & 0xffff);
    uVar2 = 0;
  }
  return uVar2;
}


/* ==== FUNC sc8581_int_isr @ 00105ee8 size=112 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 sc8581_int_isr(undefined8 param_1,long param_2)

{
  __mca_log_info("[cp_sc8581]%s:%d %s %s\n","sc8581_int_isr",0x8de,param_2 + 0xe1,"sc8581_int_isr");
  pm_wakeup_dev_event(*(undefined8 *)(param_2 + 8),500,1);
  queue_delayed_work_on(0x20,_system_wq,param_2 + 0x118,0);
  return 1;
}


/* ==== FUNC sc8581_set_operation_mode @ 00105f58 size=3104 ==== */

void sc8581_set_operation_mode(undefined8 *param_1,uint param_2)

{
  long lVar1;
  int iVar2;
  code *pcVar3;
  bool bVar4;
  uint uVar5;
  int iVar6;
  uint uVar7;
  uint uVar8;
  uint uVar9;
  ulong uVar10;
  ulong uVar11;
  ulong uVar12;
  undefined8 uVar13;
  uint uVar14;
  long lVar15;
  int local_98 [4];
  undefined4 uStack_88;
  undefined4 local_84;
  undefined4 local_80;
  undefined4 uStack_7c;
  undefined4 local_78;
  undefined4 uStack_74;
  undefined4 local_70;
  undefined4 uStack_6c;
  long local_68;
  
  lVar15 = sp_el0;
  uVar12 = (ulong)param_2;
  local_68 = *(long *)(lVar15 + 0x620);
  if (7 < param_2) {
    __mca_log_info("[cp_sc8581]%s:%d %s operation mode error%d\n","sc8581_set_operation_mode",0x3c5,
                   (long)param_1 + 0xe1,uVar12);
    uVar13 = 0xffffffff;
    goto LAB_00106b38;
  }
  uVar13 = *param_1;
  lVar15 = *(long *)(&DAT_00103148 + (long)(int)param_2 * 8);
  uVar14 = (uint)(0x606050402020100 >> ((uVar12 & 7) << 3));
  uVar9 = uVar14 & 7;
  *(undefined4 *)((long)param_1 + 0xfc) = *(undefined4 *)(&DAT_00103128 + (long)(int)param_2 * 4);
  *(uint *)(param_1 + 0x20) = uVar9;
  uVar5 = i2c_smbus_read_byte_data(uVar13,1);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,1);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0x7f;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,1,uVar5);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,1,iVar6);
  }
  if (*(int *)((long)param_1 + 0x104) != 3) {
    uVar13 = *param_1;
    uVar5 = i2c_smbus_read_byte_data(uVar13,2);
    if ((int)uVar5 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,2);
      uVar5 = 0x80;
    }
    else {
      uVar5 = uVar5 | 0xffffff80;
    }
    iVar6 = i2c_smbus_write_byte_data(uVar13,2,uVar5);
    if (iVar6 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,2,iVar6);
    }
  }
  uVar13 = *param_1;
  uVar5 = i2c_smbus_read_byte_data(uVar13,6);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,6);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0x7f;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,6,uVar5);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,6,iVar6);
  }
  sc8581_enable_busucp(param_1,1);
  uVar13 = *param_1;
  uVar5 = i2c_smbus_read_byte_data(uVar13,8);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,8);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0x7f;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,8,uVar5);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,8,iVar6);
  }
  uVar13 = *param_1;
  uVar5 = i2c_smbus_read_byte_data(uVar13,9);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,9);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0x7f;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,9,uVar5);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,9,iVar6);
  }
  uVar13 = *param_1;
  uVar5 = i2c_smbus_read_byte_data(uVar13,0x6c);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x6c);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0x7f;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,0x6c,uVar5);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0x6c,iVar6);
  }
  uVar13 = *param_1;
  uVar5 = i2c_smbus_read_byte_data(uVar13,0x6d);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x6d);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0x7f;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,0x6d,uVar5);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0x6d,iVar6);
  }
  iVar6 = *(int *)(param_1 + 0x13);
  uVar13 = *param_1;
  if (iVar6 < 0x1163) {
    iVar6 = 0x1162;
  }
  uVar5 = i2c_smbus_read_byte_data(uVar13,1);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,1);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0xffffffe0;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,1,uVar5 | (iVar6 - 0x1162U) / 0x19 & 0x1f);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,1,iVar6);
  }
  if (*(int *)((long)param_1 + 0x104) != 3) {
    uVar13 = *param_1;
    uVar5 = i2c_smbus_read_byte_data(uVar13,2);
    if ((int)uVar5 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,2);
      uVar5 = 4;
    }
    else {
      uVar5 = uVar5 & 0xfffffff0 | 4;
    }
    iVar6 = i2c_smbus_write_byte_data(uVar13,2,uVar5);
    if (iVar6 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,2,iVar6);
    }
  }
  iVar6 = *(int *)((long)param_1 + 0x9c);
  uVar13 = *param_1;
  if (iVar6 < 0x1163) {
    iVar6 = 0x1162;
  }
  uVar5 = i2c_smbus_read_byte_data(uVar13,0x6c);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x6c);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0xffffffe0;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,0x6c,uVar5 | (iVar6 - 0x1162U) / 0x19 & 0x1f);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0x6c,iVar6);
  }
  bVar4 = *(int *)((long)param_1 + 0x104) != 3;
  iVar6 = *(int *)((long)param_1 + lVar15 * 4 + 0xb0);
  local_80 = 15000;
  if (bVar4) {
    local_80 = 14000;
  }
  local_78 = 0x1d4c;
  if (bVar4) {
    local_78 = 7000;
  }
  uVar5 = *(uint *)((long)param_1 + 0xfc);
  uStack_7c = 22000;
  local_70 = 0xea6;
  if (bVar4) {
    local_70 = 0xdac;
  }
  uStack_74 = 0x33f4;
  uStack_6c = 0x157c;
  if (2 < uVar5) {
LAB_00106b70:
                    /* WARNING: Does not return */
    pcVar3 = (code *)SoftwareBreakpoint(0x5512,0x106b74);
    (*pcVar3)();
  }
  lVar1 = (long)param_1 + 0xe1;
  __mca_log_info("[cp_sc8581]%s:%d %s threshold= %d, min = %d, max =%d\n","sc8581_set_busovp_th",
                 0x1f5,lVar1,iVar6,local_98[(ulong)uVar5 * 2 + 6],local_98[(ulong)uVar5 * 2 + 7]);
  uVar10 = (ulong)*(uint *)((long)param_1 + 0xfc);
  if (2 < *(uint *)((long)param_1 + 0xfc)) goto LAB_00106b70;
  iVar2 = local_98[uVar10 * 2 + 6];
  if ((local_98[uVar10 * 2 + 6] <= iVar6) &&
     (iVar2 = local_98[uVar10 * 2 + 7], iVar6 <= local_98[uVar10 * 2 + 7])) {
    iVar2 = iVar6;
  }
  uVar5 = *(int *)((long)param_1 + 0x104) - 1;
  if (uVar5 < 3) {
    uVar11 = -(ulong)(uVar5 >> 0x1f) & 0xfffffffc00000000 | (ulong)uVar5 << 2;
    local_98[3] = *(undefined4 *)(&DAT_00103188 + uVar11);
    uStack_88 = *(undefined4 *)(&DAT_001031a0 + uVar11);
    local_98[0] = *(int *)(&DAT_00103194 + uVar11);
    local_98[1] = *(undefined4 *)(&DAT_001031ac + uVar11);
    local_84 = *(undefined4 *)(&DAT_001031b8 + uVar11);
    local_98[2] = *(undefined4 *)(&DAT_001031c4 + uVar11);
    uVar8 = 0;
    if (local_98[uVar10] != 0) {
      uVar8 = (iVar2 - local_98[uVar10 + 3]) / local_98[uVar10];
    }
    uVar5 = 0x3cfcfc >> (ulong)((uint)(((ulong)uVar5 & 0x1fffff) << 3) & 0x1f);
    __mca_log_info("[cp_sc8581]%s:%d %s bus_ovpth= %d, val = %d\n","sc8581_set_busovp_th",0x216,
                   lVar1,iVar2,uVar8 & 0xff);
    uVar13 = *param_1;
    uVar7 = i2c_smbus_read_byte_data(uVar13,5);
    if ((int)uVar7 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,5);
      uVar7 = 0;
    }
    iVar6 = i2c_smbus_write_byte_data(uVar13,5,uVar7 & (uVar5 ^ 0xffffffff) | uVar8 << 2 & uVar5);
    if (iVar6 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,5,iVar6);
    }
  }
  else {
    __mca_log_info("[cp_sc8581]%s:%d %s chip_vendor =%x no valid\n","sc8581_set_busovp_th",0x210,
                   lVar1,*(int *)((long)param_1 + 0x104));
  }
  iVar6 = *(int *)((long)param_1 + lVar15 * 4 + 0xbc);
  if (*(int *)((long)param_1 + 0x104) == 3) {
    if (iVar6 == 0x1d4c) goto LAB_0010673c;
LAB_0010670c:
    uVar5 = (iVar6 + -11000) / 1000;
  }
  else {
    if (iVar6 != 0x1964) goto LAB_0010670c;
LAB_0010673c:
    uVar5 = 0xf;
  }
  uVar13 = *param_1;
  uVar8 = i2c_smbus_read_byte_data(uVar13,3);
  if ((int)uVar8 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,3);
    uVar8 = 0;
  }
  else {
    uVar8 = uVar8 & 0xfffffff0;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,3,uVar8 | uVar5 & 0xf);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,3,iVar6);
  }
  iVar6 = *(int *)((long)param_1 + lVar15 * 4 + 200);
  if (*(int *)((long)param_1 + 0x104) == 3) {
    if (iVar6 < 0x835) {
      iVar6 = 0x834;
    }
    uVar5 = (iVar6 - 0x834U) / 0x96;
  }
  else {
    if (iVar6 < 0x9c5) {
      iVar6 = 0x9c4;
    }
    uVar5 = (iVar6 - 0x9c4U) / 0x7d;
  }
  uVar13 = *param_1;
  uVar8 = i2c_smbus_read_byte_data(uVar13,6);
  if ((int)uVar8 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,6);
    uVar8 = 0;
  }
  else {
    uVar8 = uVar8 & 0xffffffe0;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,6,uVar8 | uVar5 & 0x1f);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,6,iVar6);
  }
  iVar6 = *(int *)(param_1 + 0x14);
  if (*(int *)((long)param_1 + 0x104) == 3) {
    if (iVar6 == 0x1d4c) goto LAB_001068d4;
LAB_001068a4:
    uVar5 = (iVar6 + -11000) / 1000;
  }
  else {
    if (iVar6 != 0x1964) goto LAB_001068a4;
LAB_001068d4:
    uVar5 = 0xf;
  }
  uVar13 = *param_1;
  uVar8 = i2c_smbus_read_byte_data(uVar13,4);
  if ((int)uVar8 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,4);
    uVar8 = 0;
  }
  else {
    uVar8 = uVar8 & 0xfffffff0;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,4,uVar8 | uVar5 & 0xf);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,4,iVar6);
  }
  iVar6 = *(int *)((long)param_1 + 0xa4);
  uVar13 = *param_1;
  if (iVar6 < 0x12c1) {
    iVar6 = 0x12c0;
  }
  uVar5 = i2c_smbus_read_byte_data(uVar13,5);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,5);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0xfffffffc;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,5,uVar5 | (iVar6 - 0x12c0U) / 200 & 3);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,5,iVar6);
  }
  sc8581_set_pmid2outuvp_th(param_1,*(undefined4 *)(param_1 + 0x15));
  iVar6 = *(int *)((long)param_1 + 0xac);
  uVar13 = *param_1;
  if (iVar6 < 0xc9) {
    iVar6 = 200;
  }
  uVar5 = i2c_smbus_read_byte_data(uVar13,8);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,8);
    uVar5 = 0;
  }
  else {
    uVar5 = uVar5 & 0xfffffff8;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,8,uVar5 | (iVar6 - 200U) / 100 & 7);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,8,iVar6);
  }
  __mca_log_info("[cp_sc8581]%s:%d %s set operation mode %d reg %d work_mode %d\n",
                 "sc8581_set_operation_mode",0x3cc,lVar1,uVar12,uVar9,
                 *(undefined4 *)((long)param_1 + 0xfc));
  uVar13 = *param_1;
  uVar9 = i2c_smbus_read_byte_data(uVar13,0xe);
  if ((int)uVar9 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xe);
    uVar9 = 0;
  }
  else {
    uVar9 = uVar9 & 0xfffffff8;
  }
  iVar6 = i2c_smbus_write_byte_data(uVar13,0xe,uVar9 | uVar14);
  if (iVar6 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xe,iVar6);
  }
  uVar13 = 0;
LAB_00106b38:
  lVar15 = sp_el0;
  if (*(long *)(lVar15 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar13);
  }
  return;
}


/* ==== FUNC sc8581_set_fsw @ 00106b78 size=296 ==== */

void sc8581_set_fsw(undefined8 *param_1,int param_2)

{
  int iVar1;
  int iVar2;
  uint uVar3;
  int iVar4;
  undefined8 uVar5;
  
  iVar2 = *(int *)(param_1 + 0x1b);
  iVar4 = iVar2;
  if (iVar2 <= param_2) {
    iVar4 = param_2;
  }
  iVar1 = *(int *)((long)param_1 + 0xd4);
  if (param_2 <= *(int *)((long)param_1 + 0xd4)) {
    iVar1 = iVar4;
  }
  iVar4 = 0;
  if (*(int *)((long)param_1 + 0xdc) != 0) {
    iVar4 = (iVar1 - iVar2) / *(int *)((long)param_1 + 0xdc);
  }
  __mca_log_info("[cp_sc8581]%s:%d %s fsw: %d, val: %d\n","sc8581_set_fsw",0x55f,
                 (long)param_1 + 0xe1,iVar1,iVar4);
  iVar2 = *(int *)((long)param_1 + 0x104);
  uVar5 = *param_1;
  uVar3 = i2c_smbus_read_byte_data(uVar5,0xc);
  if (iVar2 == 3) {
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xc);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 0xffffff87;
    }
    uVar3 = uVar3 | iVar4 << 3 & 0x78U;
  }
  else {
    if ((int)uVar3 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xc);
      uVar3 = 0;
    }
    else {
      uVar3 = uVar3 & 7;
    }
    uVar3 = uVar3 | iVar4 << 3;
  }
  iVar4 = i2c_smbus_write_byte_data(uVar5,0xc,uVar3);
  if (iVar4 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xc,iVar4);
  }
  return;
}


/* ==== FUNC sc8581_enable_busucp @ 00106ca0 size=432 ==== */

void sc8581_enable_busucp(undefined8 *param_1,ulong param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_1;
  uVar3 = 0;
  if ((param_2 & 1) == 0) {
    uVar3 = 0xffffff80;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,7);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,7,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,7,iVar2);
  }
  uVar4 = *param_1;
  uVar3 = 0;
  if ((param_2 & 1) == 0) {
    uVar3 = 2;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,7);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffffd;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,7,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,7,iVar2);
  }
  uVar4 = *param_1;
  uVar3 = 0;
  if ((param_2 & 1) == 0) {
    uVar3 = 8;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,7);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffff7;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,7,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,7,iVar2);
  }
  return;
}


/* ==== FUNC sc8581_set_pmid2outuvp_th @ 00106e50 size=344 ==== */

void sc8581_set_pmid2outuvp_th(undefined8 *param_1,int param_2)

{
  uint uVar1;
  int iVar2;
  undefined8 uVar3;
  uint uVar4;
  
  if (*(int *)((long)param_1 + 0x104) == 3) {
    uVar4 = 5;
    if (param_2 < 8) {
      uVar4 = 0;
    }
  }
  else {
    if (param_2 < 0x65) {
      param_2 = 100;
    }
    uVar4 = (param_2 - 100U) / 0x32 & 7;
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,9);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,9);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffff8;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,9,uVar1 | uVar4);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,9,iVar2);
  }
  if ((*(int *)((long)param_1 + 0x104) == 3) && (*(char *)((long)param_1 + 0x1ae) != '\0')) {
    sc8581_set_key(param_1,1);
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x84,3);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x84,iVar2);
    }
    sc8581_set_key(param_1,0);
    __mca_log_info("[cp_sc8581]%s:%d cp set vout2out uvp high: %d\n","sc8581_set_vout2out_uvp",700,1
                  );
  }
  return;
}


/* ==== FUNC sc8581_set_key @ 00106fa8 size=540 ==== */

void sc8581_set_key(undefined8 *param_1,ulong param_2)

{
  uint uVar1;
  int iVar2;
  char *pcVar3;
  undefined8 uVar4;
  uint uVar5;
  int iVar6;
  
  uVar5 = 0;
  iVar6 = 10;
  while( true ) {
    uVar1 = i2c_smbus_read_byte_data(*param_1,0x76);
    if ((int)uVar1 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x76);
    }
    else {
      uVar5 = uVar1 & 0xff;
    }
    __mca_log_info("[cp_sc8581]%s:%d %s register 0x76 = 0x%x\n","sc8581_set_key",0x29b,uVar5);
    if (((uVar5 & 1) != 0) && ((param_2 & 1) != 0)) break;
    if (((uVar5 & 1) == 0) && ((param_2 & 1) == 0)) {
      pcVar3 = "[cp_sc8581]%s:%d exit key mode\n";
      uVar4 = 0x2a2;
      goto LAB_001071a0;
    }
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x76,0x44);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x76,iVar2);
    }
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x76,0x41);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x76,iVar2);
    }
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x76,0x47);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x76,iVar2);
    }
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x76,0x41);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x76,iVar2);
    }
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x76,0x4d);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x76,iVar2);
    }
    iVar2 = i2c_smbus_write_byte_data(*param_1,0x76,0x41);
    if (iVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x76,iVar2);
    }
    iVar6 = iVar6 + -1;
    if (iVar6 == 0) {
      return;
    }
  }
  pcVar3 = "[cp_sc8581]%s:%d enter key mode\n";
  uVar4 = 0x29d;
LAB_001071a0:
  __mca_log_info(pcVar3,"sc8581_set_key",uVar4);
  return;
}


/* ==== FUNC ops_cp_enable_charge @ 001071c8 size=44 ==== */

undefined8 ops_cp_enable_charge(undefined4 param_1,undefined8 param_2)

{
  sc8581_enable_charge(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_enable_charge @ 001071f8 size=88 ==== */

int ops_cp_enable_charge(undefined4 param_1,long param_2)

{
  int iVar1;
  
  iVar1 = sy6541_enable_charge(param_2,param_1);
  if (iVar1 != 0) {
    __mca_log_err("[cp_sy6541]%s:%d %s failed enable cp charge\n","ops_cp_enable_charge",0x543,
                  param_2 + 0xe1);
  }
  return iVar1;
}


/* ==== FUNC ops_cp_get_charge_enable @ 00107254 size=156 ==== */

uint ops_cp_get_charge_enable(byte *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  
  uVar2 = i2c_smbus_read_byte_data(*param_2,0xb);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xb,uVar2);
    __mca_log_err("[cp_sc8581]%s:%d %s failed get enable cp charge status ret =%d\n",
                  "ops_cp_get_charge_enable",0x736,(long)param_2 + 0xe1,uVar2);
  }
  else {
    uVar1 = uVar2 >> 7;
    uVar2 = 0;
    *param_1 = (byte)uVar1 & 1;
  }
  return uVar2;
}


/* ==== FUNC ops_cp_get_charge_enable @ 001072f4 size=156 ==== */

uint ops_cp_get_charge_enable(byte *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  
  uVar2 = i2c_smbus_read_byte_data(*param_2,10);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,10,uVar2);
    __mca_log_err("[cp_sy6541]%s:%d %s failed get enable cp charge status ret =%d\n",
                  "ops_cp_get_charge_enable",0x54e,(long)param_2 + 0xe1,uVar2);
  }
  else {
    uVar1 = uVar2 >> 1;
    uVar2 = 0;
    *param_1 = (byte)uVar1 & 1;
  }
  return uVar2;
}


/* ==== FUNC ops_cp_get_present @ 00107394 size=20 ==== */

undefined8 ops_cp_get_present(undefined1 *param_1,long param_2)

{
  *param_1 = *(undefined1 *)(param_2 + 0xe0);
  return 0;
}


/* ==== FUNC ops_cp_get_present @ 001073ac size=20 ==== */

undefined8 ops_cp_get_present(undefined1 *param_1,long param_2)

{
  *param_1 = *(undefined1 *)(param_2 + 0xe0);
  return 0;
}


/* ==== FUNC ops_cp_get_vbatt @ 001073c4 size=40 ==== */

void ops_cp_get_vbatt(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,5,param_1);
  return;
}


/* ==== FUNC ops_cp_get_vbatt @ 001073f0 size=40 ==== */

void ops_cp_get_vbatt(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,5,param_1);
  return;
}


/* ==== FUNC ops_cp_get_ibatt @ 0010741c size=40 ==== */

void ops_cp_get_ibatt(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,6,param_1);
  return;
}


/* ==== FUNC ops_cp_get_battery_temmperature @ 00107448 size=40 ==== */

void ops_cp_get_battery_temmperature(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,7,param_1);
  return;
}


/* ==== FUNC ops_cp_get_battery_present @ 00107474 size=116 ==== */

uint ops_cp_get_battery_present(byte *param_1,undefined8 *param_2)

{
  uint uVar1;
  byte bVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_2,0x10);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x10,uVar1);
    bVar2 = 0;
  }
  else {
    bVar2 = (byte)(uVar1 >> 3) & 1;
    uVar1 = 0;
  }
  *param_1 = bVar2;
  return uVar1;
}


/* ==== FUNC ops_cp_get_battery_present @ 001074ec size=116 ==== */

uint ops_cp_get_battery_present(byte *param_1,undefined8 *param_2)

{
  uint uVar1;
  byte bVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_2,0x10);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x10,uVar1);
    bVar2 = 0;
  }
  else {
    bVar2 = (byte)(uVar1 >> 3) & 1;
    uVar1 = 0;
  }
  *param_1 = bVar2;
  return uVar1;
}


/* ==== FUNC ops_cp_get_vbus @ 00107564 size=40 ==== */

void ops_cp_get_vbus(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,1,param_1);
  return;
}


/* ==== FUNC ops_cp_get_vbus @ 00107590 size=40 ==== */

void ops_cp_get_vbus(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,1,param_1);
  return;
}


/* ==== FUNC ops_cp_get_ibus @ 001075bc size=40 ==== */

void ops_cp_get_ibus(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,0,param_1);
  return;
}


/* ==== FUNC ops_cp_get_ibus @ 001075e8 size=40 ==== */

void ops_cp_get_ibus(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,0,param_1);
  return;
}


/* ==== FUNC ops_cp_enable_wpcgate @ 00107614 size=164 ==== */

undefined8 ops_cp_enable_wpcgate(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0x10;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0xb);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xb);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffef;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0xb,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xb,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_cp_enable_wpcgate @ 001076bc size=164 ==== */

undefined8 ops_cp_enable_wpcgate(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0x10;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0xb);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xb);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffef;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0xb,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xb,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_cp_enable_ovpgate @ 00107764 size=44 ==== */

undefined8 ops_cp_enable_ovpgate(undefined4 param_1,undefined8 param_2)

{
  sc8581_enable_ovpgate(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_enable_ovpgate @ 00107794 size=44 ==== */

undefined8 ops_cp_enable_ovpgate(undefined4 param_1,undefined8 param_2)

{
  sy6541_enable_ovpgate(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_enable_ovpgate_with_check @ 001077c4 size=128 ==== */

undefined8 ops_cp_enable_ovpgate_with_check(uint param_1,byte param_2,undefined8 param_3)

{
  uint uVar1;
  
  uVar1 = 1 << (ulong)(param_1 & 0x1f);
  if ((param_2 & 1) == 0) {
    ops_cp_enable_ovpgate_with_check_ovp_type = ops_cp_enable_ovpgate_with_check_ovp_type | uVar1;
    if (ops_cp_enable_ovpgate_with_check_ovp_enable_flag == '\0') {
      return 0;
    }
  }
  else {
    ops_cp_enable_ovpgate_with_check_ovp_type =
         ops_cp_enable_ovpgate_with_check_ovp_type & (uVar1 ^ 0xffffffff);
    if ((ops_cp_enable_ovpgate_with_check_ovp_type != 0) ==
        (ops_cp_enable_ovpgate_with_check_ovp_enable_flag == '\0')) {
      return 0;
    }
  }
  ops_cp_enable_ovpgate_with_check_ovp_enable_flag = param_2 & 1;
  sc8581_enable_ovpgate(param_3,param_2 & 1);
  return 0;
}


/* ==== FUNC ops_cp_enable_ovpgate_with_check @ 00107848 size=128 ==== */

undefined8 ops_cp_enable_ovpgate_with_check(uint param_1,byte param_2,undefined8 param_3)

{
  uint uVar1;
  
  uVar1 = 1 << (ulong)(param_1 & 0x1f);
  if ((param_2 & 1) == 0) {
    ops_cp_enable_ovpgate_with_check_ovp_type = ops_cp_enable_ovpgate_with_check_ovp_type | uVar1;
    if (ops_cp_enable_ovpgate_with_check_ovp_enable_flag == '\0') {
      return 0;
    }
  }
  else {
    ops_cp_enable_ovpgate_with_check_ovp_type =
         ops_cp_enable_ovpgate_with_check_ovp_type & (uVar1 ^ 0xffffffff);
    if ((ops_cp_enable_ovpgate_with_check_ovp_type != 0) ==
        (ops_cp_enable_ovpgate_with_check_ovp_enable_flag == '\0')) {
      return 0;
    }
  }
  ops_cp_enable_ovpgate_with_check_ovp_enable_flag = param_2 & 1;
  sy6541_enable_ovpgate(param_3,param_2 & 1);
  return 0;
}


/* ==== FUNC ops_cp_get_ovpgate_status @ 001078cc size=244 ==== */

uint ops_cp_get_ovpgate_status(byte *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  long lVar3;
  
  lVar3 = (long)param_2 + 0xe1;
  uVar2 = i2c_smbus_read_byte_data(*param_2,0xf);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xf,uVar2);
    __mca_log_info("[cp_sc8581]%s:%d %s ovpgate_status SC8581_REG_0F=0x%x\n",
                   "sc8581_get_ovpgate_status",0x47e,lVar3,0);
    __mca_log_info("[cp_sc8581]%s:%d %s get ovpgate status fail\n","sc8581_get_ovpgate_status",0x480
                   ,lVar3);
    __mca_log_info("[cp_sc8581]%s:%d %s failed get cp ovpgate status\n","ops_cp_get_ovpgate_status",
                   0x81d,lVar3);
  }
  else {
    __mca_log_info("[cp_sc8581]%s:%d %s ovpgate_status SC8581_REG_0F=0x%x\n",
                   "sc8581_get_ovpgate_status",0x47e,lVar3,uVar2 & 0xff);
    uVar1 = uVar2 >> 7;
    uVar2 = 0;
    *param_1 = (byte)uVar1 & 1;
  }
  return uVar2;
}


/* ==== FUNC ops_cp_get_ovpgate_status @ 001079c4 size=244 ==== */

uint ops_cp_get_ovpgate_status(byte *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  long lVar3;
  
  lVar3 = (long)param_2 + 0xe1;
  uVar2 = i2c_smbus_read_byte_data(*param_2,0xf);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xf,uVar2);
    __mca_log_info("[cp_sy6541]%s:%d %s ovpgate_status SY6541_REG_0F=0x%x\n",
                   "sy6541_get_ovpgate_status",0x35b,lVar3,0);
    __mca_log_info("[cp_sy6541]%s:%d %s get ovpgate status fail\n","sy6541_get_ovpgate_status",0x35d
                   ,lVar3);
    __mca_log_info("[cp_sy6541]%s:%d %s failed get cp ovpgate status\n","ops_cp_get_ovpgate_status",
                   0x5f9,lVar3);
  }
  else {
    __mca_log_info("[cp_sy6541]%s:%d %s ovpgate_status SY6541_REG_0F=0x%x\n",
                   "sy6541_get_ovpgate_status",0x35b,lVar3,uVar2 & 0xff);
    uVar1 = uVar2 >> 7;
    uVar2 = 0;
    *param_1 = (byte)uVar1 & 1;
  }
  return uVar2;
}


/* ==== FUNC ops_cp_get_vusb @ 00107abc size=40 ==== */

void ops_cp_get_vusb(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,2,param_1);
  return;
}


/* ==== FUNC ops_cp_get_vusb @ 00107ae8 size=40 ==== */

void ops_cp_get_vusb(undefined8 param_1,undefined8 param_2)

{
  cp_get_adc_data(param_2,2,param_1);
  return;
}


/* ==== FUNC ops_cp_set_mode @ 00107b14 size=88 ==== */

int ops_cp_set_mode(undefined4 param_1,long param_2)

{
  int iVar1;
  
  iVar1 = sc8581_set_operation_mode(param_2,param_1);
  if (iVar1 != 0) {
    __mca_log_err("[cp_sc8581]%s:%d %s failed set cp charge mode\n","ops_cp_set_mode",0x7a8,
                  param_2 + 0xe1);
  }
  return iVar1;
}


/* ==== FUNC ops_cp_set_mode @ 00107b70 size=88 ==== */

int ops_cp_set_mode(undefined4 param_1,long param_2)

{
  int iVar1;
  
  iVar1 = sy6541_set_operation_mode(param_2,param_1);
  if (iVar1 != 0) {
    __mca_log_err("[cp_sy6541]%s:%d %s failed set cp charge mode\n","ops_cp_set_mode",0x591,
                  param_2 + 0xe1);
  }
  return iVar1;
}


/* ==== FUNC ops_cp_get_mode @ 00107bcc size=184 ==== */

uint ops_cp_get_mode(uint *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  
  uVar2 = i2c_smbus_read_byte_data(*param_2,0xe);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xe,uVar2);
    __mca_log_info("[cp_sc8581]%s:%d %s get operation mode fail\n","sc8581_get_operation_mode",0x3db
                   ,(long)param_2 + 0xe1);
    __mca_log_err("[cp_sc8581]%s:%d %s failed to get div_mode\n","ops_cp_get_mode",0x7b4,
                  (long)param_2 + 0xe1);
  }
  else {
    uVar1 = uVar2 & 7;
    uVar2 = 0;
    *param_1 = uVar1;
  }
  return uVar2;
}


/* ==== FUNC ops_cp_get_mode @ 00107c88 size=184 ==== */

uint ops_cp_get_mode(uint *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  
  uVar2 = i2c_smbus_read_byte_data(*param_2,0xe);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xe,uVar2);
    __mca_log_info("[cp_sy6541]%s:%d %s get operation mode fail\n","sy6541_get_operation_mode",0x2af
                   ,(long)param_2 + 0xe1);
    __mca_log_err("[cp_sy6541]%s:%d %s failed to get div_mode\n","ops_cp_get_mode",0x59c,
                  (long)param_2 + 0xe1);
  }
  else {
    uVar1 = uVar2 & 7;
    uVar2 = 0;
    *param_1 = uVar1;
  }
  return uVar2;
}


/* ==== FUNC ops_cp_device_init @ 00107d44 size=84 ==== */

int ops_cp_device_init(undefined8 param_1,long param_2)

{
  int iVar1;
  
  iVar1 = sc8581_init_device(param_2);
  if (iVar1 != 0) {
    __mca_log_err("[cp_sc8581]%s:%d %s failed init cp init device\n","ops_cp_device_init",0x7c1,
                  param_2 + 0xe1);
  }
  return iVar1;
}


/* ==== FUNC ops_cp_device_init @ 00107d9c size=36 ==== */

undefined8 ops_cp_device_init(undefined8 param_1,undefined8 param_2)

{
  sy6541_init_device(param_2);
  return 0;
}


/* ==== FUNC ops_cp_enable_adc @ 00107dc4 size=164 ==== */

undefined8 ops_cp_enable_adc(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0xffffff80;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0x15,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0x15,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_cp_enable_adc @ 00107e6c size=164 ==== */

undefined8 ops_cp_enable_adc(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0xffffff80;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0x15,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x15,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_cp_get_bypass_support @ 00107f14 size=68 ==== */

undefined8 ops_cp_get_bypass_support(undefined1 *param_1)

{
  *param_1 = 1;
  __mca_log_info("[cp_sc8581]%s:%d %s %d\n","ops_cp_get_bypass_support",0x7d3,
                 "ops_cp_get_bypass_support",1);
  return 0;
}


/* ==== FUNC ops_cp_get_bypass_support @ 00107f5c size=68 ==== */

undefined8 ops_cp_get_bypass_support(undefined1 *param_1)

{
  *param_1 = 1;
  __mca_log_info("[cp_sy6541]%s:%d %s %d\n","ops_cp_get_bypass_support",0x5b7,
                 "ops_cp_get_bypass_support",1);
  return 0;
}


/* ==== FUNC ops_cp_dump_register @ 00107fa4 size=32 ==== */

undefined8 ops_cp_dump_register(void)

{
  sc8581_dump_important_regs();
  return 0;
}


/* ==== FUNC ops_cp_dump_register @ 00107fc8 size=32 ==== */

undefined8 ops_cp_dump_register(void)

{
  sy6541_dump_important_regs();
  return 0;
}


/* ==== FUNC ops_cp_get_chip_vendor @ 00107fec size=64 ==== */

undefined8 ops_cp_get_chip_vendor(undefined4 *param_1,long param_2)

{
  *param_1 = *(undefined4 *)(param_2 + 0x104);
  __mca_log_info("[cp_sc8581]%s:%d %s %d\n","ops_cp_get_chip_vendor",0x71c,param_2 + 0xe1);
  return 0;
}


/* ==== FUNC ops_cp_get_chip_vendor @ 00108030 size=64 ==== */

undefined8 ops_cp_get_chip_vendor(undefined4 *param_1,long param_2)

{
  *param_1 = *(undefined4 *)(param_2 + 0x104);
  __mca_log_info("[cp_sy6541]%s:%d %s %d\n","ops_cp_get_chip_vendor",0x538,param_2 + 0xe1);
  return 0;
}


/* ==== FUNC ops_enable_acdrv_manual @ 00108074 size=164 ==== */

undefined8 ops_enable_acdrv_manual(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0x20;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0xb);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xb);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffdf;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0xb,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xb,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_enable_acdrv_manual @ 0010811c size=164 ==== */

undefined8 ops_enable_acdrv_manual(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0x20;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0xb);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xb);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffdf;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0xb,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xb,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_cp_set_adjustadble_timeout @ 001081c4 size=144 ==== */

undefined8 ops_cp_set_adjustadble_timeout(undefined4 param_1,undefined8 *param_2)

{
  int iVar1;
  undefined8 uVar2;
  
  uVar2 = *param_2;
  iVar1 = i2c_smbus_read_byte_data(uVar2,0xd);
  if (iVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xd,iVar1);
  }
  iVar1 = i2c_smbus_write_byte_data(uVar2,0xd,param_1);
  if (iVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xd,iVar1);
  }
  return 0;
}


/* ==== FUNC ops_cp_set_adjustadble_timeout @ 00108258 size=160 ==== */

undefined8 ops_cp_set_adjustadble_timeout(uint param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  undefined8 uVar3;
  
  uVar3 = *param_2;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0xd);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xd);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffc0;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0xd,uVar1 | param_1 & 0x3f);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xd,iVar2);
  }
  return 0;
}


/* ==== FUNC ops_cp_get_int_stat @ 001082fc size=300 ==== */

uint ops_cp_get_int_stat(uint param_1,byte *param_2,undefined8 *param_3)

{
  uint uVar1;
  uint uVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_3,0x10);
  if (-1 < (int)uVar1) {
    uVar2 = uVar1;
    uVar1 = 0;
    if (param_1 < 6) goto LAB_00108340;
LAB_00108398:
    *param_2 = 0;
    goto joined_r0x001083f0;
  }
  __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                 "cp_read_byte",0x4c,0x10,uVar1);
  uVar2 = 0;
  if (5 < param_1) goto LAB_00108398;
LAB_00108340:
  switch((ulong)(&switchD_00108358::switchdataD_00100582)[param_1] * 4 + 0x10835c) {
  case 0x10835c:
    *param_2 = (byte)(uVar2 >> 5) & 1;
    break;
  case 0x1083a8:
    *param_2 = (byte)(uVar2 >> 4) & 1;
    goto joined_r0x001083c0;
  case 0x1083b8:
    *param_2 = (byte)(uVar2 >> 3) & 1;
joined_r0x001083c0:
    if (uVar1 == 0) {
      return 0;
    }
    goto LAB_001083f4;
  case 0x1083c8:
    *param_2 = (byte)(uVar2 >> 2) & 1;
    break;
  case 0x1083d8:
    *param_2 = (byte)(uVar2 >> 1) & 1;
    break;
  case 0x1083e8:
    *param_2 = (byte)uVar2 & 1;
  }
joined_r0x001083f0:
  if (uVar1 != 0) {
LAB_001083f4:
    __mca_log_info("[cp_sc8581]%s:%d failed get int stat %d\n","ops_cp_get_int_stat",0x6f9,param_1);
  }
  return uVar1;
}


/* ==== FUNC ops_cp_get_int_stat @ 0010842c size=300 ==== */

uint ops_cp_get_int_stat(uint param_1,byte *param_2,undefined8 *param_3)

{
  uint uVar1;
  uint uVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_3,0x10);
  if (-1 < (int)uVar1) {
    uVar2 = uVar1;
    uVar1 = 0;
    if (param_1 < 6) goto LAB_00108470;
LAB_001084c8:
    *param_2 = 0;
    goto joined_r0x00108520;
  }
  __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                 "cp_read_byte",0x4b,0x10,uVar1);
  uVar2 = 0;
  if (5 < param_1) goto LAB_001084c8;
LAB_00108470:
  switch((ulong)(&switchD_00108488::switchdataD_00100588)[param_1] * 4 + 0x10848c) {
  case 0x10848c:
    *param_2 = (byte)(uVar2 >> 5) & 1;
    break;
  case 0x1084d8:
    *param_2 = (byte)(uVar2 >> 4) & 1;
    goto joined_r0x001084f0;
  case 0x1084e8:
    *param_2 = (byte)(uVar2 >> 3) & 1;
joined_r0x001084f0:
    if (uVar1 == 0) {
      return 0;
    }
    goto LAB_00108524;
  case 0x1084f8:
    *param_2 = (byte)(uVar2 >> 2) & 1;
    break;
  case 0x108508:
    *param_2 = (byte)(uVar2 >> 1) & 1;
    break;
  case 0x108518:
    *param_2 = (byte)uVar2 & 1;
  }
joined_r0x00108520:
  if (uVar1 != 0) {
LAB_00108524:
    __mca_log_info("[cp_sy6541]%s:%d failed get int stat %d\n","ops_cp_get_int_stat",0x50f,param_1);
  }
  return uVar1;
}


/* ==== FUNC ops_cp_get_errorhl_stat @ 0010855c size=212 ==== */

uint ops_cp_get_errorhl_stat(undefined4 *param_1,undefined8 *param_2)

{
  uint uVar1;
  undefined4 uVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_2,10);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,10,uVar1);
    __mca_log_err("[cp_sc8581]%s:%d %s get pmid error stat fail\n","ops_cp_get_errorhl_stat",0x867,
                  (long)param_2 + 0xe1);
    return uVar1;
  }
  *param_1 = 0;
  if ((uVar1 >> 4 & 1) == 0) {
    if ((uVar1 >> 3 & 1) == 0) {
      uVar2 = 0;
      goto LAB_001085f8;
    }
    uVar2 = 2;
  }
  else {
    uVar2 = 1;
  }
  *param_1 = uVar2;
LAB_001085f8:
  __mca_log_info("[cp_sc8581]%s:%d %s val: 0x%02x, stat: %d","ops_cp_get_errorhl_stat",0x871,
                 (long)param_2 + 0xe1,uVar1 & 0xff,uVar2);
  return 0;
}


/* ==== FUNC ops_cp_get_errorhl_stat @ 00108634 size=212 ==== */

uint ops_cp_get_errorhl_stat(undefined4 *param_1,undefined8 *param_2)

{
  uint uVar1;
  undefined4 uVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_2,10);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,10,uVar1);
    __mca_log_err("[cp_sy6541]%s:%d %s get pmid error stat fail\n","ops_cp_get_errorhl_stat",0x635,
                  (long)param_2 + 0xe1);
    return uVar1;
  }
  *param_1 = 0;
  if ((uVar1 >> 4 & 1) == 0) {
    if ((uVar1 >> 3 & 1) == 0) {
      uVar2 = 0;
      goto LAB_001086d0;
    }
    uVar2 = 2;
  }
  else {
    uVar2 = 1;
  }
  *param_1 = uVar2;
LAB_001086d0:
  __mca_log_info("[cp_sy6541]%s:%d %s val: 0x%02x, stat: %d","ops_cp_get_errorhl_stat",0x63e,
                 (long)param_2 + 0xe1,uVar1 & 0xff,uVar2);
  return 0;
}


/* ==== FUNC ops_cp_enable_busucp @ 0010870c size=44 ==== */

undefined8 ops_cp_enable_busucp(undefined4 param_1,undefined8 param_2)

{
  sc8581_enable_busucp(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_enable_busucp @ 0010873c size=44 ==== */

undefined8 ops_cp_enable_busucp(undefined4 param_1,undefined8 param_2)

{
  sy6541_enable_busucp(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_set_fsw @ 0010876c size=44 ==== */

undefined8 ops_cp_set_fsw(undefined4 param_1,undefined8 param_2)

{
  sc8581_set_fsw(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_set_fsw @ 0010879c size=44 ==== */

undefined8 ops_cp_set_fsw(undefined4 param_1,undefined8 param_2)

{
  sy6541_set_fsw(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_set_default_fsw @ 001087cc size=36 ==== */

undefined8 ops_cp_set_default_fsw(undefined8 param_1)

{
  sc8581_set_fsw(param_1,600);
  return 0;
}


/* ==== FUNC ops_cp_set_default_fsw @ 001087f4 size=36 ==== */

undefined8 ops_cp_set_default_fsw(undefined8 param_1)

{
  sy6541_set_fsw(param_1,600);
  return 0;
}


/* ==== FUNC ops_cp_get_fsw @ 0010881c size=248 ==== */

uint ops_cp_get_fsw(int *param_1,undefined8 *param_2)

{
  int iVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  
  iVar1 = *(int *)((long)param_2 + 0x104);
  uVar2 = i2c_smbus_read_byte_data(*param_2,0xc);
  uVar4 = uVar2;
  if (iVar1 == 3) {
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xc,uVar2);
      uVar4 = 0;
      uVar3 = 0;
    }
    else {
      uVar3 = uVar2 >> 3 & 0xf;
      uVar2 = 0;
    }
  }
  else {
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0xc,uVar2);
      uVar4 = 0;
    }
    else {
      uVar2 = 0;
    }
    uVar3 = uVar4 >> 3 & 0x1f;
  }
  *param_1 = *(int *)(param_2 + 0x1b) + *(int *)((long)param_2 + 0xdc) * uVar3;
  __mca_log_info("[cp_sc8581]%s:%d %s byte: %02x, val: %d, fsw: %d\n","sc8581_get_fsw",0x574,
                 (long)param_2 + 0xe1,uVar4 & 0xff);
  return uVar2;
}


/* ==== FUNC ops_cp_get_fsw @ 00108918 size=172 ==== */

uint ops_cp_get_fsw(int *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  
  uVar1 = i2c_smbus_read_byte_data(*param_2,0xc);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xc,uVar1);
    uVar2 = 0;
  }
  else {
    uVar2 = uVar1;
    uVar1 = 0;
  }
  *param_1 = *(int *)(param_2 + 0x1b) + *(int *)((long)param_2 + 0xdc) * (uVar2 >> 3 & 0xf);
  __mca_log_info("[cp_sy6541]%s:%d %s byte: %02x, val: %d, fsw: %d\n","sy6541_get_fsw",0x3c9,
                 (long)param_2 + 0xe1,uVar2 & 0xff);
  return uVar1;
}


/* ==== FUNC ops_cp_get_fsw_step @ 001089c8 size=28 ==== */

undefined8 ops_cp_get_fsw_step(undefined4 *param_1,long param_2)

{
  *param_1 = 600;
  if (param_2 != 0) {
    *param_1 = *(undefined4 *)(param_2 + 0xdc);
  }
  return 0;
}


/* ==== FUNC ops_cp_get_fsw_step @ 001089e8 size=28 ==== */

undefined8 ops_cp_get_fsw_step(undefined4 *param_1,long param_2)

{
  *param_1 = 600;
  if (param_2 != 0) {
    *param_1 = *(undefined4 *)(param_2 + 0xdc);
  }
  return 0;
}


/* ==== FUNC ops_cp_get_tdie @ 00108a08 size=304 ==== */

undefined8 ops_cp_get_tdie(int *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  
  *param_1 = 0;
  uVar4 = 0;
  uVar3 = 0;
  if (*(int *)((long)param_2 + 0x104) == 3) {
    uVar1 = i2c_smbus_read_byte_data(*param_2,0x27);
    if ((int)uVar1 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x27,uVar1);
      uVar4 = 0;
    }
    else {
      uVar4 = uVar1 & 0xff;
      uVar1 = 0;
    }
    uVar2 = i2c_smbus_read_byte_data(*param_2,0x28);
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x28,uVar2);
      uVar3 = 0;
      if (uVar2 == 0 && uVar1 == 0) goto LAB_00108af0;
    }
    else {
      uVar3 = uVar2 & 0xff;
      if (uVar1 == 0) goto LAB_00108af0;
    }
    __mca_log_err("[cp_sc8581]%s:%d read tdie adc failed, ret=%d\n","sc8581_get_tdie",0x585);
  }
  else {
LAB_00108af0:
    *param_1 = uVar3 * 5;
    __mca_log_info("[cp_sc8581]%s:%d %s byte_h: %02x, byte_l: %02x, val: %d, tdie: %d\n",
                   "sc8581_get_tdie",0x58d,(long)param_2 + 0xe1,uVar4,uVar3,uVar3);
  }
  return 0;
}


/* ==== FUNC ops_cp_get_tdie @ 00108b3c size=268 ==== */

uint ops_cp_get_tdie(uint *param_1,undefined8 *param_2)

{
  uint uVar1;
  uint uVar2;
  uint uVar3;
  uint uVar4;
  
  uVar1 = i2c_smbus_read_byte_data(*param_2,0x23);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x23,uVar1);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar1 & 0xff;
    uVar1 = 0;
  }
  uVar2 = i2c_smbus_read_byte_data(*param_2,0x24);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x24,uVar2);
    uVar3 = 0;
  }
  else {
    uVar3 = uVar2 & 0xff;
    uVar2 = 0;
  }
  *param_1 = (uVar3 * 0x1ef) / 1000;
  __mca_log_info("[cp_sy6541]%s:%d %s byte_h: %02x, byte_l: %02x, val: %d, tdie: %d\n",
                 "sy6541_get_tdie",0x3db,(long)param_2 + 0xe1,uVar4,uVar3,uVar3);
  return uVar2 | uVar1;
}


/* ==== FUNC ops_cp_enable_qb @ 00108c4c size=44 ==== */

undefined8 ops_cp_enable_qb(undefined4 param_1,undefined8 param_2)

{
  sc8581_enable_qb(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_set_pmid2outuvp_th @ 00108c7c size=44 ==== */

undefined8 ops_cp_set_pmid2outuvp_th(undefined4 param_1,undefined8 param_2)

{
  sc8581_set_pmid2outuvp_th(param_2,param_1);
  return 0;
}


/* ==== FUNC ops_cp_set_rcp @ 00108cac size=208 ==== */

undefined8 ops_cp_set_rcp(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0xffffff80;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0x40);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0x40);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0x40,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0x40,iVar2);
  }
  __mca_log_info("[cp_sc8581]%s:%d %s disable rcp: %d\n","sc8581_disable_rcp",0x156,
                 (long)param_2 + 0xe1,uVar3 & 0xff);
  return 0;
}


/* ==== FUNC ops_cp_set_rcp @ 00108d80 size=208 ==== */

undefined8 ops_cp_set_rcp(ulong param_1,undefined8 *param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_2;
  uVar3 = 0xffffff80;
  if ((param_1 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0x25);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x25);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0x25,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x25,iVar2);
  }
  __mca_log_info("[cp_sy6541]%s:%d %s disable rcp: %d\n","sy6541_disable_rcp",0x14f,
                 (long)param_2 + 0xe1,uVar3 & 0xff);
  return 0;
}


/* ==== FUNC ops_cp_set_revchg @ 00108e54 size=924 ==== */

undefined8 ops_cp_set_revchg(ulong param_1,undefined8 *param_2)

{
  long lVar1;
  uint uVar2;
  uint uVar3;
  int iVar4;
  
  iVar4 = 0;
  lVar1 = (long)param_2 + 0xe1;
  do {
    if ((param_1 & 1) == 0) {
      sc8581_enable_charge(param_2,0);
      sc8581_enable_qb(param_2,0);
      sc8581_set_operation_mode(param_2,1);
      uVar2 = i2c_smbus_read_byte_data(*param_2,0xe);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0xe);
        __mca_log_info("[cp_sc8581]%s:%d %s get operation mode fail\n","sc8581_get_operation_mode",
                       0x3db,lVar1);
        uVar2 = 0;
      }
      else {
        uVar2 = uVar2 & 7;
      }
      uVar3 = i2c_smbus_read_byte_data(*param_2,0xb);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0xb);
        uVar3 = 0;
      }
      else {
        uVar3 = uVar3 >> 7 & 1;
      }
      __mca_log_info("[cp_sc8581]%s:%d cp mode: %d, charging_enable: %d","sc8581_set_revchg",0x46f,
                     uVar2,uVar3);
      if ((uVar2 == 1) && (uVar3 == 0)) {
        return 0;
      }
    }
    else {
      sc8581_set_operation_mode(param_2,5);
      sc8581_enable_ovpgate(param_2,1);
      uVar2 = i2c_smbus_read_byte_data(*param_2,0xb);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0xb,uVar2);
        __mca_log_info("[cp_sc8581]%s:%d %s ovpgate_status SC8581_REG_0B=0x%x\n",
                       "sc8581_get_ovpgate_enable",0x44a,lVar1,0);
        __mca_log_info("[cp_sc8581]%s:%d %s get ovpgate enable fail\n","sc8581_get_ovpgate_enable",
                       0x44c,lVar1);
        uVar2 = 0;
      }
      else {
        __mca_log_info("[cp_sc8581]%s:%d %s ovpgate_status SC8581_REG_0B=0x%x\n",
                       "sc8581_get_ovpgate_enable",0x44a,lVar1,uVar2 & 0xff);
        uVar2 = uVar2 >> 3 & 1;
      }
      uVar3 = i2c_smbus_read_byte_data(*param_2,0xe);
      if ((int)uVar3 < 0) {
        __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4c,0xe);
        __mca_log_info("[cp_sc8581]%s:%d %s get operation mode fail\n","sc8581_get_operation_mode",
                       0x3db,lVar1);
        uVar3 = 0;
      }
      else {
        uVar3 = uVar3 & 7;
      }
      __mca_log_info("[cp_sc8581]%s:%d cp mode: %d, ovpgate_enable status: %d","sc8581_set_revchg",
                     0x464,uVar3,uVar2);
      if ((uVar2 != 0) && (uVar3 == 5)) {
        return 0;
      }
    }
    __mca_log_info("[cp_sc8581]%s:%d %s failed set revchg, retry: %d\n","ops_cp_set_revchg",0x82e,
                   lVar1,iVar4);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    iVar4 = iVar4 + 1;
    if (iVar4 == 10) {
      return 0xffffffff;
    }
  } while( true );
}


/* ==== FUNC ops_cp_set_revchg @ 001091f4 size=1300 ==== */

undefined8 ops_cp_set_revchg(ulong param_1,undefined8 *param_2)

{
  long lVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  int iVar5;
  undefined8 uVar6;
  
  iVar5 = 0;
  lVar1 = (long)param_2 + 0xe1;
  do {
    uVar6 = *param_2;
    uVar2 = i2c_smbus_read_byte_data(uVar6,0xb);
    if ((param_1 & 1) == 0) {
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xb);
        uVar2 = 0;
      }
      else {
        uVar2 = uVar2 & 0xffffffbf;
      }
      iVar3 = i2c_smbus_write_byte_data(uVar6,0xb,uVar2);
      if (iVar3 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x59,0xb,iVar3);
      }
      sy6541_enable_charge(param_2,0);
      uVar6 = *param_2;
      uVar2 = i2c_smbus_read_byte_data(uVar6,0xb);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xb);
        uVar2 = 0;
      }
      else {
        uVar2 = uVar2 & 0xffffffdf;
      }
      iVar3 = i2c_smbus_write_byte_data(uVar6,0xb,uVar2);
      if (iVar3 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x59,0xb,iVar3);
      }
      sy6541_set_operation_mode(param_2,1);
      uVar2 = i2c_smbus_read_byte_data(*param_2,0xe);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xe);
        __mca_log_info("[cp_sy6541]%s:%d %s get operation mode fail\n","sy6541_get_operation_mode",
                       0x2af,lVar1);
        uVar2 = 0;
      }
      else {
        uVar2 = uVar2 & 7;
      }
      uVar4 = i2c_smbus_read_byte_data(*param_2,10);
      if ((int)uVar4 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,10);
        uVar4 = 0;
      }
      else {
        uVar4 = uVar4 >> 1 & 1;
      }
      __mca_log_info("[cp_sy6541]%s:%d cp mode: %d, charging_enable: %d","sy6541_set_revchg",0x34d,
                     uVar2,uVar4);
      if ((uVar2 == 1) && (uVar4 == 0)) {
        return 0;
      }
    }
    else {
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xb);
        uVar2 = 0x40;
      }
      else {
        uVar2 = uVar2 | 0x40;
      }
      iVar3 = i2c_smbus_write_byte_data(uVar6,0xb,uVar2);
      if (iVar3 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x59,0xb,iVar3);
      }
      sy6541_set_operation_mode(param_2,5);
      sy6541_enable_ovpgate(param_2,1);
      uVar6 = *param_2;
      uVar2 = i2c_smbus_read_byte_data(uVar6,0xb);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xb);
        uVar2 = 0x20;
      }
      else {
        uVar2 = uVar2 | 0x20;
      }
      iVar3 = i2c_smbus_write_byte_data(uVar6,0xb,uVar2);
      if (iVar3 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x59,0xb,iVar3);
      }
      uVar2 = i2c_smbus_read_byte_data(*param_2,0xb);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xb,uVar2);
        __mca_log_info("[cp_sy6541]%s:%d %s ovpgate_status SY6541_REG_0B=0x%x\n",
                       "sy6541_get_ovpgate_enable",0x31a,lVar1,0);
        __mca_log_info("[cp_sy6541]%s:%d %s get ovpgate enable fail\n","sy6541_get_ovpgate_enable",
                       0x31c,lVar1);
        uVar2 = 0;
      }
      else {
        __mca_log_info("[cp_sy6541]%s:%d %s ovpgate_status SY6541_REG_0B=0x%x\n",
                       "sy6541_get_ovpgate_enable",0x31a,lVar1,uVar2 & 0xff);
        uVar2 = uVar2 >> 3 & 1;
      }
      uVar4 = i2c_smbus_read_byte_data(*param_2,0xe);
      if ((int)uVar4 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xe);
        __mca_log_info("[cp_sy6541]%s:%d %s get operation mode fail\n","sy6541_get_operation_mode",
                       0x2af,lVar1);
        uVar4 = 0;
      }
      else {
        uVar4 = uVar4 & 7;
      }
      __mca_log_info("[cp_sy6541]%s:%d cp mode: %d, ovpgate_enable status: %d","sy6541_set_revchg",
                     0x343,uVar4,uVar2);
      if ((uVar2 != 0) && (uVar4 == 5)) {
        return 0;
      }
    }
    __mca_log_info("[cp_sy6541]%s:%d %s failed set revchg, retry: %d\n","ops_cp_set_revchg",0x608,
                   lVar1,iVar5);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    __const_udelay(0x418958);
    iVar5 = iVar5 + 1;
    if (iVar5 == 10) {
      return 0xffffffff;
    }
  } while( true );
}


/* ==== FUNC sc8581_enable_charge @ 00109708 size=208 ==== */

void sc8581_enable_charge(undefined8 *param_1,uint param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_1;
  uVar3 = 0xffffff80;
  if ((param_2 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0xb);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xb);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0xb,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xb,iVar2);
  }
  __mca_log_info("[cp_sc8581]%s:%d %s enable cp: %d\n","sc8581_enable_charge",0x12e,
                 (long)param_1 + 0xe1,param_2 & 1);
  return;
}


/* ==== FUNC sc8581_enable_qb @ 001097d8 size=208 ==== */

void sc8581_enable_qb(undefined8 *param_1,uint param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_1;
  uVar3 = 0x40;
  if ((param_2 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0xb);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4c,0xb);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffbf;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0xb,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x5b,0xb,iVar2);
  }
  __mca_log_info("[cp_sc8581]%s:%d %s enable qb: %d\n","sc8581_enable_qb",0x148,(long)param_1 + 0xe1
                 ,param_2 & 1);
  return;
}


/* ==== FUNC sc8581_dump_log_head @ 001098ac size=72 ==== */

int sc8581_dump_log_head(long param_1,char *param_2,int param_3)

{
  char *__format;
  int iVar1;
  
  iVar1 = 0;
  if (param_1 != 0) {
    __format = "cp_vusb cp_vbus cp_ibus cp_ibat cp_vbat cp_vout ";
    if (*(int *)(param_1 + 0x114) != 0) {
      __format = "cp_vusb1 cp_vbus1 cp_ibus1 cp_ibat1 cp_vbat1 cp_vout1 ";
    }
    iVar1 = snprintf(param_2,(long)param_3,__format);
  }
  return iVar1;
}


/* ==== FUNC sc8581_dump_log_context @ 001098f8 size=312 ==== */

void sc8581_dump_log_context(long param_1,char *param_2,int param_3)

{
  long lVar1;
  int iVar2;
  char *__format;
  ulong uVar3;
  ulong uVar4;
  ulong uVar5;
  ulong uVar6;
  ulong uVar7;
  undefined4 uVar8;
  undefined8 local_50;
  uint local_48;
  uint local_44;
  undefined8 local_40;
  long local_38;
  
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  if (param_1 == 0) {
    __format = "%-8d%-8d%-8d%-8d%-8d%-8d";
    uVar8 = 0xffffffff;
    uVar3 = 0xffffffff;
    uVar4 = 0xffffffff;
    uVar5 = 0xffffffff;
    uVar6 = 0xffffffff;
    uVar7 = 0xffffffff;
  }
  else {
    local_40 = 0;
    local_44 = 0;
    local_48 = 0;
    local_50 = 0;
    cp_get_adc_data(param_1,1,(long)&local_40 + 4);
    cp_get_adc_data(param_1,2,&local_40);
    cp_get_adc_data(param_1,0,&local_44);
    cp_get_adc_data(param_1,6,&local_48);
    cp_get_adc_data(param_1,5,(long)&local_50 + 4);
    cp_get_adc_data(param_1,4,&local_50);
    uVar3 = local_40 & 0xffffffff;
    uVar4 = local_40 >> 0x20;
    uVar7 = local_50 >> 0x20;
    uVar6 = (ulong)local_48;
    uVar5 = (ulong)local_44;
    uVar8 = (undefined4)local_50;
    if (*(int *)(param_1 + 0x114) == 0) {
      __format = "%-8u%-8u%-8u%-8u%-8u%-8u";
    }
    else {
      __format = "%-9u%-9u%-9u%-9u%-9u%-9u";
    }
  }
  iVar2 = snprintf(param_2,(long)param_3,__format,uVar3,uVar4,uVar5,uVar6,uVar7,uVar8);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(iVar2);
  }
  return;
}


/* ==== FUNC sc8581_i2c_complete @ 00109a34 size=76 ==== */

void sc8581_i2c_complete(long param_1)

{
  long lVar1;
  
  if ((param_1 != 0x20) && (lVar1 = *(long *)(param_1 + 0x98), lVar1 != 0)) {
    *(undefined1 *)(lVar1 + 0x1ad) = 1;
    __mca_log_info("[cp_sc8581]%s:%d %s sc8581 i2c complete!\n","sc8581_i2c_complete",0xa1b,
                   lVar1 + 0xe1);
  }
  return;
}


/* ==== FUNC sc8581_suspend @ 00109a84 size=264 ==== */

int sc8581_suspend(long param_1)

{
  int iVar1;
  uint uVar2;
  undefined8 *puVar3;
  undefined8 uVar4;
  
  puVar3 = *(undefined8 **)(param_1 + 0x98);
  __mca_log_info("[cp_sc8581]%s:%d %s sc8581 suspend!\n","sc8581_suspend",0x9fd,(long)puVar3 + 0xe1)
  ;
  if (*(int *)((long)puVar3 + 0x104) == 5) {
    iVar1 = sy_cp_enable_adc(puVar3,0);
    if (iVar1 != 0) {
      __mca_log_err("[cp_sc8581]%s:%d %s failed to disable ADC\n","sc8581_suspend",0xa03,
                    (long)puVar3 + 0xe1);
    }
  }
  else {
    uVar4 = *puVar3;
    uVar2 = i2c_smbus_read_byte_data(uVar4,0x15);
    if ((int)uVar2 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4c,0x15);
      uVar2 = 0;
    }
    else {
      uVar2 = uVar2 & 0x7f;
    }
    iVar1 = i2c_smbus_write_byte_data(uVar4,0x15,uVar2);
    if (iVar1 < 0) {
      __mca_log_info("[cp_sc8581]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x5b,0x15,iVar1);
    }
    iVar1 = 0;
  }
  *(undefined1 *)((long)puVar3 + 0x1ad) = 0;
  return iVar1;
}


/* ==== FUNC sc8581_resume @ 00109b90 size=8 ==== */

undefined8 sc8581_resume(void)

{
  return 0;
}


/* ==== FUNC sy_cp_enable_adc @ 00109b9c size=164 ==== */

undefined8 sy_cp_enable_adc(undefined8 *param_1,ulong param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_1;
  uVar3 = 0xffffff80;
  if ((param_2 & 1) == 0) {
    uVar3 = 0;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,0x15,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x15,iVar2);
  }
  return 0;
}


/* ==== FUNC is_sy6541_cp @ 00109c44 size=552 ==== */

uint is_sy6541_cp(undefined8 *param_1)

{
  uint uVar1;
  long lVar2;
  
  lVar2 = (long)param_1 + 0xe1;
  uVar1 = i2c_smbus_read_byte_data(*param_1,0x6e);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x6e,uVar1);
    msleep(100);
    __mca_log_info("[cp_sy6541]%s:%d  %s failed to read sy6541 device id, retry count = %d\n",
                   "is_sy6541_cp",0x73b,lVar2,1);
    uVar1 = i2c_smbus_read_byte_data(*param_1,0x6e);
    if ((int)uVar1 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4b,0x6e,uVar1);
      msleep(100);
      __mca_log_info("[cp_sy6541]%s:%d  %s failed to read sy6541 device id, retry count = %d\n",
                     "is_sy6541_cp",0x73b,lVar2,2);
      uVar1 = i2c_smbus_read_byte_data(*param_1,0x6e);
      if ((int)uVar1 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0x6e,uVar1);
        msleep(100);
        __mca_log_info("[cp_sy6541]%s:%d  %s failed to read sy6541 device id, retry count = %d\n",
                       "is_sy6541_cp",0x73b,lVar2,3);
        uVar1 = i2c_smbus_read_byte_data(*param_1,0x6e);
        if ((int)uVar1 < 0) {
          __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                         ,"cp_read_byte",0x4b,0x6e,uVar1);
          msleep(100);
          __mca_log_info("[cp_sy6541]%s:%d  %s failed to read sy6541 device id, retry count = %d\n",
                         "is_sy6541_cp",0x73b,lVar2,4);
          uVar1 = i2c_smbus_read_byte_data(*param_1,0x6e);
          if ((int)uVar1 < 0) {
            __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                           ,"cp_read_byte",0x4b,0x6e,uVar1);
            msleep(100);
            __mca_log_info("[cp_sy6541]%s:%d  %s failed to read sy6541 device id, retry count = %d\n"
                           ,"is_sy6541_cp",0x73b,lVar2,5);
            __mca_log_info("[cp_sy6541]%s:%d %s failed to detect sy6541 device. retry %d times\n",
                           "is_sy6541_cp",0x742,lVar2,5);
            return uVar1;
          }
        }
      }
    }
  }
  return uVar1 & 0xff;
}


/* ==== FUNC sy6541_probe @ 00109e70 size=556 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 sy6541_probe(long param_1)

{
  int iVar1;
  undefined8 *puVar2;
  undefined8 uVar3;
  char *pcVar4;
  long lVar5;
  
  puVar2 = *(undefined8 **)(param_1 + 8);
  if (puVar2[0xe] == 0) {
    iVar1 = devm_gpio_request(puVar2,*(undefined4 *)(param_1 + 0x1a0),*puVar2);
  }
  else {
    iVar1 = devm_gpio_request(puVar2,*(undefined4 *)(param_1 + 0x1a0));
  }
  if (iVar1 < 0) {
    pcVar4 = "[cp_sy6541]%s:%d  %s failed to master request gpio\n";
    uVar3 = 0x6df;
  }
  else {
    gpio_to_desc(*(undefined4 *)(param_1 + 0x1a0));
    uVar3 = gpiod_to_irq();
    *(int *)(param_1 + 0x1a4) = (int)uVar3;
    if (*(int *)(param_1 + 0x1a0) < 0) {
      pcVar4 = "[cp_sy6541]%s:%d %s failed to master get gpio_irq\n";
      uVar3 = 0x6e5;
    }
    else {
      lVar5 = (*(long **)(param_1 + 8))[0xe];
      if (lVar5 == 0) {
        lVar5 = **(long **)(param_1 + 8);
      }
      iVar1 = request_threaded_irq(uVar3,sy6541_int_isr,0,0x2002,lVar5,param_1);
      if (-1 < iVar1) {
        irq_set_irq_wake(*(undefined4 *)(param_1 + 0x1a4),1);
        sy6541_init_device(param_1);
        *(undefined8 *)(param_1 + 0x118) = 0xfffffffe0;
        *(long *)(param_1 + 0x120) = param_1 + 0x120;
        *(long *)(param_1 + 0x128) = param_1 + 0x120;
        *(code **)(param_1 + 0x130) = sy6541_irq_handler;
        init_timer_key(param_1 + 0x148,&delayed_work_timer_fn,0x200000,0,0);
        queue_delayed_work_on(0x20,_system_wq,param_1 + 0x118,0);
        *(undefined2 *)(param_1 + 0x1ac) = 0x101;
        _reg_info_0 = 0;
        pcVar4 = "sy6541_01";
        if (*(int *)(param_1 + 0x114) != 1) {
          pcVar4 = "sy6541_00";
        }
        *(undefined1 *)(param_1 + 0xe0) = 1;
        reg_info_1 = 1;
        mca_debugfs_create_group(pcVar4,&cp_sy6541_debugfs_field_tbl,3,param_1);
        platform_class_cp_register_ops(*(undefined4 *)(param_1 + 0x114),&sy6541_chg_ops,param_1);
        mca_log_charge_log_register(5,&g_sy6541_log_ops,param_1);
        uVar3 = *(undefined8 *)(param_1 + 8);
        device_set_wakeup_capable(uVar3,1);
        device_wakeup_enable(uVar3);
        __mca_log_err("[cp_sy6541]%s:%d %s probe success %d\n","sy6541_probe",0x77a,param_1 + 0xe1,0
                     );
        return 0;
      }
      pcVar4 = "[cp_sy6541]%s:%d %s failed to master request irq\n";
      uVar3 = 0x6ed;
    }
  }
  __mca_log_info(pcVar4,"sy6541_register_irq",uVar3,param_1 + 0xe1);
  __mca_log_err("[cp_sy6541]%s:%d %s failed to int irq\n","sy6541_probe",0x75c,param_1 + 0xe1);
  return 0xffffffff;
}


/* ==== FUNC sy6541_init_device @ 0010a09c size=1680 ==== */

void sy6541_init_device(undefined8 *param_1)

{
  uint uVar1;
  int iVar2;
  undefined8 uVar3;
  
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0xe);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xe);
    uVar1 = 8;
  }
  else {
    uVar1 = uVar1 | 8;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0xe,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xe,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0xd);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xd);
    uVar1 = 0x28;
  }
  else {
    uVar1 = uVar1 & 0xffffffc0 | uVar1 & 7 | 0x28;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0xd,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xd,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,7);
    uVar1 = 0x10;
  }
  else {
    uVar1 = uVar1 & 0xffffffcf | 0x10;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,7,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,7,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,3);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,3);
    uVar1 = 0x80;
  }
  else {
    uVar1 = uVar1 | 0xffffff80;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,3,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,3,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffbf;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x15,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x15,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x15);
    uVar1 = 0;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x15,uVar1 & 0xfffffffe);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x15,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x16);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
    uVar1 = 0;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x16,uVar1 & 0x7f);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x16,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x16);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffbf;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x16,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x16,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x16);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffdf;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x16,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x16,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x16);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xffffffef;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x16,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x16,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x16);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffff7;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x16,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x16,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x16);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x16);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffffe;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x16,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x16,iVar2);
  }
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0x15);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x15);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0x15,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x15,iVar2);
  }
  sy6541_set_operation_mode(param_1,1);
  *(undefined4 *)((long)param_1 + 0xdc) = 0x32;
  *(undefined8 *)((long)param_1 + 0xd4) = 0x12c0000041a;
  sy6541_set_fsw(param_1,600);
  uVar3 = *param_1;
  uVar1 = i2c_smbus_read_byte_data(uVar3,0xf6);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xf6);
    uVar1 = 0x20;
  }
  else {
    uVar1 = uVar1 | 0x20;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar3,0xf6,uVar1);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xf6,iVar2);
  }
  __mca_log_err("[cp_sy6541]%s:%d %s success to init CP device\n","sy6541_init_device",0x4f6,
                (long)param_1 + 0xe1);
  return;
}


/* ==== FUNC sy6541_irq_handler @ 0010a730 size=208 ==== */

void sy6541_irq_handler(long param_1)

{
  uint uVar1;
  undefined8 uVar2;
  byte bVar3;
  
  uVar1 = i2c_smbus_read_byte_data(*(undefined8 *)(param_1 + -0x118),0x10);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x10);
    if (sy6541_irq_handler_last_usb_present == 0) goto LAB_0010a7c0;
LAB_0010a7a8:
    bVar3 = 0;
    uVar2 = 0x16;
  }
  else {
    if ((uVar1 & 1) == (uint)sy6541_irq_handler_last_usb_present) goto LAB_0010a7c0;
    if ((uVar1 & 1) == 0) goto LAB_0010a7a8;
    bVar3 = 1;
    uVar2 = 0x15;
  }
  mca_event_block_notify(3,uVar2,0);
  sy6541_irq_handler_last_usb_present = bVar3;
LAB_0010a7c0:
  __mca_log_info("[cp_sy6541]%s:%d %s handler\n","sy6541_irq_handler",0x6a1,param_1 + -0x37);
  if (*(char *)(param_1 + 0x95) != '\0') {
    sy6541_dump_important_regs((undefined8 *)(param_1 + -0x118));
  }
  return;
}


/* ==== FUNC sy6541_int_isr @ 0010a804 size=112 ==== */

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

undefined8 sy6541_int_isr(undefined8 param_1,long param_2)

{
  __mca_log_info("[cp_sy6541]%s:%d %s %s\n","sy6541_int_isr",0x6aa,param_2 + 0xe1,"sy6541_int_isr");
  pm_wakeup_dev_event(*(undefined8 *)(param_2 + 8),500,1);
  queue_delayed_work_on(0x20,_system_wq,param_2 + 0x118,0);
  return 1;
}


/* ==== FUNC sy6541_set_operation_mode @ 0010a874 size=2244 ==== */

void sy6541_set_operation_mode(undefined8 *param_1,uint param_2)

{
  long lVar1;
  int iVar2;
  code *pcVar3;
  uint uVar4;
  int iVar5;
  uint uVar6;
  uint uVar7;
  ulong uVar8;
  ulong uVar9;
  undefined8 uVar10;
  uint uVar11;
  long lVar12;
  int local_88 [12];
  long local_58;
  
  lVar12 = sp_el0;
  uVar9 = (ulong)param_2;
  local_58 = *(long *)(lVar12 + 0x620);
  if (7 < param_2) {
    __mca_log_info("[cp_sy6541]%s:%d %s operation mode error%d\n","sy6541_set_operation_mode",0x299,
                   (long)param_1 + 0xe1,uVar9);
    uVar10 = 0xffffffff;
    goto LAB_0010b0fc;
  }
  uVar10 = *param_1;
  lVar12 = *(long *)(&DAT_001031d0 + (long)(int)param_2 * 8);
  uVar11 = (uint)(0x606050402020100 >> ((uVar9 & 7) << 3));
  uVar7 = uVar11 & 7;
  *(undefined4 *)((long)param_1 + 0xfc) = *(undefined4 *)(&DAT_00103128 + (long)(int)param_2 * 4);
  *(uint *)(param_1 + 0x20) = uVar7;
  uVar4 = i2c_smbus_read_byte_data(uVar10,1);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,1);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar4 & 0x7f;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,1,uVar4);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,1,iVar5);
  }
  uVar10 = *param_1;
  uVar4 = i2c_smbus_read_byte_data(uVar10,6);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,6);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar4 & 0x7f;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,6,uVar4);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,6,iVar5);
  }
  sy6541_enable_busucp(param_1,1);
  uVar10 = *param_1;
  uVar4 = i2c_smbus_read_byte_data(uVar10,2);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,2);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar4 & 0xfffffffc;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,2,uVar4);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,2,iVar5);
  }
  uVar10 = *param_1;
  uVar4 = i2c_smbus_read_byte_data(uVar10,2);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,2);
    uVar4 = 4;
  }
  else {
    uVar4 = uVar4 & 0xfffffff3 | 4;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,2,uVar4);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,2,iVar5);
  }
  iVar5 = *(int *)(param_1 + 0x13);
  uVar10 = *param_1;
  if (iVar5 < 0x1163) {
    iVar5 = 0x1162;
  }
  uVar4 = i2c_smbus_read_byte_data(uVar10,1);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,1);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar4 & 0xffffffe0;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,1,uVar4 | (iVar5 - 0x1162U) / 0x19 & 0x1f);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,1,iVar5);
  }
  uVar4 = *(uint *)((long)param_1 + 0xfc);
  iVar5 = *(int *)((long)param_1 + lVar12 * 4 + 0xb0);
  local_88[6] = 15000;
  local_88[7] = 27000;
  local_88[8] = 0x1d4c;
  local_88[9] = 0x34bc;
  local_88[10] = 0xea6;
  local_88[0xb] = 0x1a5e;
  if (2 < uVar4) {
LAB_0010b130:
                    /* WARNING: Does not return */
    pcVar3 = (code *)SoftwareBreakpoint(0x5512,0x10b134);
    (*pcVar3)();
  }
  lVar1 = (long)param_1 + 0xe1;
  __mca_log_info("[cp_sy6541]%s:%d %s threshold= %d, min = %d, max =%d\n","sy6541_set_busovp_th",
                 0x1b5,lVar1,iVar5,local_88[(ulong)uVar4 * 2 + 6],local_88[(ulong)uVar4 * 2 + 7]);
  uVar8 = (ulong)*(uint *)((long)param_1 + 0xfc);
  if (2 < *(uint *)((long)param_1 + 0xfc)) goto LAB_0010b130;
  iVar2 = local_88[uVar8 * 2 + 6];
  if ((local_88[uVar8 * 2 + 6] <= iVar5) &&
     (iVar2 = local_88[uVar8 * 2 + 7], iVar5 <= local_88[uVar8 * 2 + 7])) {
    iVar2 = iVar5;
  }
  local_88[0] = 800;
  local_88[3] = 15000;
  local_88[4] = 0x1d4c;
  local_88[5] = 0xea6;
  local_88[1] = 400;
  local_88[2] = 200;
  uVar4 = 0;
  if (local_88[uVar8] != 0) {
    uVar4 = (iVar2 - local_88[uVar8 + 3]) / local_88[uVar8];
  }
  __mca_log_info("[cp_sy6541]%s:%d %s bus_ovpth= %d, val = %d\n","sy6541_set_busovp_th",0x1c5,lVar1,
                 iVar2,uVar4 & 0xff);
  uVar10 = *param_1;
  uVar6 = i2c_smbus_read_byte_data(uVar10,5);
  if ((int)uVar6 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,5);
    uVar6 = 0;
  }
  else {
    uVar6 = uVar6 & 3;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,5,uVar6 | uVar4 << 2);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,5,iVar5);
  }
  iVar5 = *(int *)((long)param_1 + lVar12 * 4 + 0xbc);
  if (iVar5 == 0x1d4c) {
    uVar4 = 0xf;
  }
  else {
    iVar5 = iVar5 + -11000;
    uVar4 = (uint)((ulong)((long)iVar5 * 0x10624dd3) >> 0x26) - (iVar5 >> 0x1f) & 0xf;
  }
  uVar10 = *param_1;
  uVar6 = i2c_smbus_read_byte_data(uVar10,3);
  if ((int)uVar6 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,3);
    uVar6 = 0;
  }
  else {
    uVar6 = uVar6 & 0xfffffff0;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,3,uVar6 | uVar4);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,3,iVar5);
  }
  uVar10 = *param_1;
  iVar5 = *(int *)((long)param_1 + lVar12 * 4 + 200);
  if (iVar5 < 0x835) {
    iVar5 = 0x834;
  }
  uVar4 = i2c_smbus_read_byte_data(uVar10,6);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,6);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar4 & 0xffffffe0;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,6,uVar4 | (iVar5 - 0x834U) / 0x96 & 0x1f);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,6,iVar5);
  }
  if (*(int *)(param_1 + 0x14) == 0x1d4c) {
    uVar4 = 0xf;
  }
  else {
    iVar5 = *(int *)(param_1 + 0x14) + -11000;
    uVar4 = (uint)((ulong)((long)iVar5 * 0x10624dd3) >> 0x26) - (iVar5 >> 0x1f) & 0xf;
  }
  uVar10 = *param_1;
  uVar6 = i2c_smbus_read_byte_data(uVar10,4);
  if ((int)uVar6 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,4);
    uVar6 = 0;
  }
  else {
    uVar6 = uVar6 & 0xfffffff0;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,4,uVar6 | uVar4);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,4,iVar5);
  }
  iVar5 = *(int *)((long)param_1 + 0xa4);
  uVar10 = *param_1;
  if (iVar5 < 0x12c1) {
    iVar5 = 0x12c0;
  }
  uVar4 = i2c_smbus_read_byte_data(uVar10,5);
  if ((int)uVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,5);
    uVar4 = 0;
  }
  else {
    uVar4 = uVar4 & 0xfffffffc;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,5,uVar4 | (iVar5 - 0x12c0U) / 200 & 3);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,5,iVar5);
  }
  if (*(int *)(param_1 + 0x20) - 1U < 2) {
    uVar10 = *param_1;
    uVar4 = i2c_smbus_read_byte_data(uVar10,0xf3);
    if ((int)uVar4 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4b,0xf3);
      uVar4 = 8;
    }
    else {
      uVar4 = uVar4 | 8;
    }
LAB_0010b02c:
    iVar5 = i2c_smbus_write_byte_data(uVar10,0xf3,uVar4);
    if (iVar5 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x59,0xf3,iVar5);
    }
  }
  else if (*(int *)(param_1 + 0x20) == 0) {
    uVar10 = *param_1;
    uVar4 = i2c_smbus_read_byte_data(uVar10,0xf3);
    if ((int)uVar4 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4b,0xf3);
      uVar4 = 0;
    }
    else {
      uVar4 = uVar4 & 0xfffffff7;
    }
    goto LAB_0010b02c;
  }
  __mca_log_info("[cp_sy6541]%s:%d %s set operation mode %d reg %d work_mode %d\n",
                 "sy6541_set_operation_mode",0x2a1,lVar1,uVar9,uVar7,
                 *(undefined4 *)((long)param_1 + 0xfc));
  uVar10 = *param_1;
  uVar7 = i2c_smbus_read_byte_data(uVar10,0xe);
  if ((int)uVar7 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xe);
    uVar7 = 0;
  }
  else {
    uVar7 = uVar7 & 0xfffffff8;
  }
  iVar5 = i2c_smbus_write_byte_data(uVar10,0xe,uVar7 | uVar11);
  if (iVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xe,iVar5);
  }
  uVar10 = 0;
LAB_0010b0fc:
  lVar12 = sp_el0;
  if (*(long *)(lVar12 + 0x620) != local_58) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar10);
  }
  return;
}


/* ==== FUNC sy6541_set_fsw @ 0010b138 size=460 ==== */

void sy6541_set_fsw(undefined8 *param_1,int param_2)

{
  int iVar1;
  int iVar2;
  uint uVar3;
  int iVar4;
  uint uVar5;
  undefined8 uVar6;
  
  iVar2 = *(int *)(param_1 + 0x1b);
  iVar4 = iVar2;
  if (iVar2 <= param_2) {
    iVar4 = param_2;
  }
  iVar1 = *(int *)((long)param_1 + 0xd4);
  if (param_2 <= *(int *)((long)param_1 + 0xd4)) {
    iVar1 = iVar4;
  }
  uVar5 = 0;
  if (*(int *)((long)param_1 + 0xdc) != 0) {
    uVar5 = (iVar1 - iVar2) / *(int *)((long)param_1 + 0xdc);
  }
  __mca_log_info("[cp_sy6541]%s:%d %s fsw: %d, val: %d\n","sy6541_set_fsw",0x3ba,
                 (long)param_1 + 0xe1,iVar1,uVar5);
  uVar6 = *param_1;
  uVar3 = i2c_smbus_read_byte_data(uVar6,0x28);
  if ((int)uVar3 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x28);
    uVar3 = 3;
  }
  else {
    uVar3 = uVar3 | 3;
  }
  iVar4 = i2c_smbus_write_byte_data(uVar6,0x28,uVar3);
  if (iVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x28,iVar4);
  }
  uVar6 = *param_1;
  uVar3 = i2c_smbus_read_byte_data(uVar6,0xc);
  if ((int)uVar3 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xc);
    uVar3 = 0;
  }
  else {
    uVar3 = uVar3 & 0xffffff87;
  }
  iVar4 = i2c_smbus_write_byte_data(uVar6,0xc,uVar3 | (uVar5 & 0xf) << 3);
  if (iVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xc,iVar4);
  }
  uVar6 = *param_1;
  uVar5 = i2c_smbus_read_byte_data(uVar6,0x28);
  if ((int)uVar5 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0x28);
    uVar5 = 1;
  }
  else {
    uVar5 = uVar5 & 0xfffffffc | 1;
  }
  iVar4 = i2c_smbus_write_byte_data(uVar6,0x28,uVar5);
  if (iVar4 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0x28,iVar4);
  }
  return;
}


/* ==== FUNC sy6541_enable_busucp @ 0010b304 size=432 ==== */

void sy6541_enable_busucp(undefined8 *param_1,ulong param_2)

{
  uint uVar1;
  int iVar2;
  uint uVar3;
  undefined8 uVar4;
  
  uVar4 = *param_1;
  uVar3 = 0;
  if ((param_2 & 1) == 0) {
    uVar3 = 0xffffff80;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,7);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0x7f;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,7,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,7,iVar2);
  }
  uVar4 = *param_1;
  uVar3 = 0;
  if ((param_2 & 1) == 0) {
    uVar3 = 2;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,7);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffffd;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,7,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,7,iVar2);
  }
  uVar4 = *param_1;
  uVar3 = 0;
  if ((param_2 & 1) == 0) {
    uVar3 = 8;
  }
  uVar1 = i2c_smbus_read_byte_data(uVar4,7);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,7);
    uVar1 = 0;
  }
  else {
    uVar1 = uVar1 & 0xfffffff7;
  }
  iVar2 = i2c_smbus_write_byte_data(uVar4,7,uVar1 | uVar3);
  if (iVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,7,iVar2);
  }
  return;
}


/* ==== FUNC sy6541_dump_important_regs @ 0010b4b4 size=1928 ==== */

/* WARNING: Type propagation algorithm not settling */

void sy6541_dump_important_regs(long *param_1)

{
  uint uVar1;
  int iVar2;
  long lVar3;
  uint uVar4;
  uint uVar5;
  uint uVar6;
  byte bVar7;
  uint uVar8;
  ulong uVar9;
  uint uVar10;
  uint uVar11;
  uint uVar12;
  undefined8 local_80;
  undefined8 local_78;
  undefined8 local_70;
  long local_68;
  
  lVar3 = sp_el0;
  local_68 = *(long *)(lVar3 + 0x620);
  local_80 = 0;
  local_78 = 0;
  if (*param_1 == 0) {
    __mca_log_err("[cp_sy6541]%s:%d null pointer read\n","cp_read_i2c_block_data",0x88);
LAB_0010b668:
    __mca_log_err("[cp_sy6541]%s:%d dump registers failed, base_addr: 0x%02X\n",
                  "sy6541_dump_important_regs",0x484,0);
    uVar11 = 0;
    uVar4 = 0;
    uVar10 = 0;
    uVar12 = 0;
    bVar7 = 0;
    uVar9 = 0;
  }
  else {
    iVar2 = i2c_smbus_read_i2c_block_data(*param_1,0,0x10,&local_80);
    if (iVar2 < 0) {
      __mca_log_err("[cp_sy6541]%s:%d I2C SMBus read failed, ret=%d\n","cp_read_i2c_block_data",0x8e
                    ,iVar2);
      goto LAB_0010b668;
    }
    uVar11 = (uint)local_80._1_1_;
    uVar4 = (uint)local_80._3_1_;
    uVar10 = (uint)local_80._4_1_;
    uVar12 = (uint)local_80._6_1_;
    bVar7 = local_80._7_1_;
    uVar9 = local_78 >> 0x10 & 0xff;
    __mca_log_info("[cp_sy6541]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sy6541_dump_important_regs",0x48d,(long)param_1 + 0xe1,0,local_80 & 0xff,1,
                   local_80._1_1_,2,local_80._2_1_,3,local_80._3_1_,4,local_80._4_1_,5,
                   local_80._5_1_,6,local_80._6_1_,7,local_80._7_1_);
    __mca_log_info("[cp_sy6541]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sy6541_dump_important_regs",0x48d,(long)param_1 + 0xe1,8,local_78 & 0xff,9,
                   local_78._1_1_,10,local_78._2_1_,0xb,local_78._3_1_,0xc,local_78._4_1_,0xd,
                   local_78._5_1_,0xe,local_78._6_1_,0xf,local_78._7_1_);
  }
  if ((local_78._3_1_ >> 3 & 1) != *(byte *)((long)param_1 + 0x1ac)) {
    __mca_log_info("[cp_sy6541]%s:%d set cp ovpgate not effective, repeat set ovpgate\n",
                   "sy6541_dump_important_regs",0x492);
    sy6541_enable_ovpgate(param_1,*(undefined1 *)((long)param_1 + 0x1ac));
  }
  uVar8 = (uint)uVar9;
  if (*param_1 == 0) {
    __mca_log_err("[cp_sy6541]%s:%d null pointer read\n","cp_read_i2c_block_data",0x88);
LAB_0010b86c:
    __mca_log_err("[cp_sy6541]%s:%d dump registers failed, base_addr: 0x%02X\n",
                  "sy6541_dump_important_regs",0x499,0x10);
    uVar5 = 0;
    uVar6 = 0;
    lVar3 = *param_1;
    uVar1 = 0;
    if (lVar3 == 0) goto LAB_0010b818;
LAB_0010b898:
    uVar5 = uVar1;
    iVar2 = i2c_smbus_read_i2c_block_data(lVar3,0x6e,1,&local_80);
    if (iVar2 < 0) {
      __mca_log_err("[cp_sy6541]%s:%d I2C SMBus read failed, ret=%d\n","cp_read_i2c_block_data",0x8e
                    ,iVar2);
      goto LAB_0010b8f4;
    }
    __mca_log_info("[cp_sy6541]%s:%d %s: [0x%02X]=0x%02X","sy6541_dump_important_regs",0x4ae,
                   (long)param_1 + 0xe1,0x6e,local_80 & 0xff);
  }
  else {
    iVar2 = i2c_smbus_read_i2c_block_data(*param_1,0x10,0x10,&local_80);
    if (iVar2 < 0) {
      __mca_log_err("[cp_sy6541]%s:%d I2C SMBus read failed, ret=%d\n","cp_read_i2c_block_data",0x8e
                    ,iVar2);
      goto LAB_0010b86c;
    }
    uVar5 = (uint)(byte)local_80;
    uVar6 = (uint)local_80._3_1_;
    __mca_log_info("[cp_sy6541]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sy6541_dump_important_regs",0x4a4,(long)param_1 + 0xe1,0x10,local_80 & 0xff,
                   0x11,local_80._1_1_,0x12,local_80._2_1_,0x13,local_80._3_1_,0x14,local_80._4_1_,
                   0x15,local_80._5_1_,0x16,local_80._6_1_,0x17,local_80._7_1_);
    __mca_log_info("[cp_sy6541]%s:%d %s: [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X, [0x%02X]=0x%02X"
                   ,"sy6541_dump_important_regs",0x4a4,(long)param_1 + 0xe1,0x18,local_78 & 0xff,
                   0x19,local_78._1_1_,0x1a,local_78._2_1_,0x1b,local_78._3_1_,0x1c,local_78._4_1_,
                   0x1d,local_78._5_1_,0x1e,local_78._6_1_,0x1f,local_78._7_1_);
    lVar3 = *param_1;
    uVar1 = uVar5;
    if (lVar3 != 0) goto LAB_0010b898;
LAB_0010b818:
    __mca_log_err("[cp_sy6541]%s:%d null pointer read\n","cp_read_i2c_block_data",0x88);
LAB_0010b8f4:
    __mca_log_err("[cp_sy6541]%s:%d dump registers failed, base_addr: 0x%02X\n",
                  "sy6541_dump_important_regs",0x4ab,0x6e);
  }
  if ((uVar8 >> 1 & 1) != 0) goto LAB_0010ba9c;
  lVar3 = (long)param_1 + 0xe1;
  __mca_log_info("[cp_sy6541]%s:%d %s cp switching stop, enter abnormal charging judge\n",
                 "sy6541_dump_important_regs",0x4b3,lVar3);
  local_70 = 0;
  if ((uVar5 >> 3 & 1) == 0) {
    __mca_log_info("[cp_sy6541]%s:%d VOUT UVLO\n","sy6541_abnormal_charging_judge",0x441);
    mca_event_block_notify(3,0x21,0);
  }
  if (((uVar5 ^ 0xffffffff) & 0x3f) == 0) {
    if ((uVar8 >> 3 & 1) != 0) goto LAB_0010b9cc;
LAB_0010b974:
    if ((uVar8 >> 4 & 1) != 0) goto LAB_0010b9ec;
LAB_0010b978:
    if ((uVar9 & 1) != 0) goto LAB_0010ba0c;
LAB_0010b97c:
    if (sy6541_abnormal_charging_judge_cp_cboot_short != 0) {
      __mca_log_info("[cp_sy6541]%s:%d %s CBOOT SHORT/OPEN 000\n","sy6541_abnormal_charging_judge",
                     0x451,lVar3);
      sy6541_abnormal_charging_judge_cp_cboot_short = 0;
      goto LAB_0010ba38;
    }
  }
  else {
    __mca_log_info("[cp_sy6541]%s:%d %s VIN have problem\n","sy6541_abnormal_charging_judge",0x445,
                   lVar3);
    if ((uVar8 >> 3 & 1) == 0) goto LAB_0010b974;
LAB_0010b9cc:
    __mca_log_info("[cp_sy6541]%s:%d %s VBUS_ERRORHI_STAT\n","sy6541_abnormal_charging_judge",0x447,
                   lVar3);
    if ((uVar8 >> 4 & 1) == 0) goto LAB_0010b978;
LAB_0010b9ec:
    __mca_log_info("[cp_sy6541]%s:%d %sVBUS_ERRORLO_STAT\n","sy6541_abnormal_charging_judge",0x449,
                   lVar3);
    if ((uVar9 & 1) == 0) goto LAB_0010b97c;
LAB_0010ba0c:
    __mca_log_info("[cp_sy6541]%s:%d %s CBOOT SHORT/OPEN 111\n","sy6541_abnormal_charging_judge",
                   1099,lVar3);
    if (sy6541_abnormal_charging_judge_cp_cboot_short == 0) {
      sy6541_abnormal_charging_judge_cp_cboot_short = 1;
LAB_0010ba38:
      mca_event_block_notify(3,0x20);
    }
  }
  if ((uVar11 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s VBAT_OVP\n","sy6541_abnormal_charging_judge",0x456,lVar3);
    mca_event_block_notify(3,0x18,0);
  }
  if ((uVar4 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s VUSB_OVP\n","sy6541_abnormal_charging_judge",0x45a,lVar3);
    mca_event_block_notify(3,0x17,0);
  }
  if ((uVar10 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s VWPC_OVP\n","sy6541_abnormal_charging_judge",0x45e,lVar3);
    mca_event_block_notify(3,0x1a,0);
  }
  if ((uVar12 >> 5 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s IBUS_OCP\n","sy6541_abnormal_charging_judge",0x462,lVar3);
    mca_event_block_notify(3,0x1e,0);
  }
  if ((bVar7 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s IBUS_UCP\n","sy6541_abnormal_charging_judge",0x466,lVar3);
    mca_event_block_notify(3,0x1f,0);
  }
  if (uVar8 >> 7 != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s POR_FLAG\n","sy6541_abnormal_charging_judge",0x46a,lVar3);
    mca_event_block_notify(3,0x22,0);
  }
  if ((uVar6 >> 6 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s TSHUT\n","sy6541_abnormal_charging_judge",0x46e,lVar3);
    cp_get_adc_data(param_1,8,&local_70);
    mca_event_block_notify(3,0x24,&local_70);
  }
  if ((uVar6 >> 1 & 1) != 0) {
    __mca_log_info("[cp_sy6541]%s:%d %s vbus ovp\n","sy6541_abnormal_charging_judge",0x473,lVar3);
    mca_event_block_notify(3,0x19,0);
  }
LAB_0010ba9c:
  lVar3 = sp_el0;
  if (*(long *)(lVar3 + 0x620) != local_68) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC sy6541_enable_ovpgate @ 0010bc3c size=536 ==== */

void sy6541_enable_ovpgate(undefined8 *param_1,byte param_2)

{
  byte bVar1;
  uint uVar2;
  int iVar3;
  uint uVar4;
  int iVar5;
  uint uVar6;
  undefined8 uVar7;
  
  *(byte *)((long)param_1 + 0x1ac) = param_2;
  if (*(char *)((long)param_1 + 0x1ad) == '\0') {
    msleep(0x1e);
  }
  uVar7 = *param_1;
  uVar6 = 8;
  if ((param_2 & 1) == 0) {
    uVar6 = 0;
  }
  uVar2 = i2c_smbus_read_byte_data(uVar7,0xb);
  if ((int)uVar2 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xb);
    uVar2 = 0;
  }
  else {
    uVar2 = uVar2 & 0xfffffff7;
  }
  iVar3 = i2c_smbus_write_byte_data(uVar7,0xb,uVar2 | uVar6);
  if (iVar3 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n",
                   "cp_write_byte",0x59,0xb,iVar3);
  }
  iVar3 = 0;
  uVar2 = 1;
  do {
    uVar4 = i2c_smbus_read_byte_data(*param_1,0xb);
    if ((int)uVar4 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4b,0xb);
      bVar1 = *(byte *)((long)param_1 + 0x1ac);
    }
    else {
      uVar2 = uVar4 >> 3 & 1;
      bVar1 = *(byte *)((long)param_1 + 0x1ac);
      if (bVar1 == uVar2) break;
    }
    __mca_log_info("[cp_sy6541]%s:%d %s count %d, ovpgate_en %d, penable %d\n",
                   "sy6541_enable_ovpgate",0x30a,(long)param_1 + 0xe1,iVar3,bVar1,uVar2);
    uVar7 = *param_1;
    uVar4 = i2c_smbus_read_byte_data(uVar7,0xb);
    if ((int)uVar4 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                     ,"cp_read_byte",0x4b,0xb);
      uVar4 = 0;
    }
    iVar5 = i2c_smbus_write_byte_data(uVar7,0xb,uVar4 & 0xfffffff7 | uVar6);
    if (iVar5 < 0) {
      __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                     ,"cp_write_byte",0x59,0xb,iVar5);
    }
    msleep(10);
    iVar3 = iVar3 + 1;
  } while (iVar3 != 10);
  __mca_log_err("[cp_sy6541]%s:%d %s enable %d\n","sy6541_enable_ovpgate",0x30f,(long)param_1 + 0xe1
                ,param_2 & 1);
  return;
}


/* ==== FUNC sy6541_enable_charge @ 0010be54 size=324 ==== */

uint sy6541_enable_charge(undefined8 *param_1,uint param_2)

{
  uint uVar1;
  uint uVar2;
  int iVar3;
  undefined8 uVar4;
  
  uVar1 = i2c_smbus_read_byte_data(*param_1,0xf6);
  if ((int)uVar1 < 0) {
    __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n",
                   "cp_read_byte",0x4b,0xf6,uVar1);
  }
  else {
    if ((uVar1 & 0xff) == 0x20) {
      uVar4 = *param_1;
      uVar1 = 0xffffff80;
      if ((param_2 & 1) == 0) {
        uVar1 = 0;
      }
      uVar2 = i2c_smbus_read_byte_data(uVar4,0xb);
      if ((int)uVar2 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c read byte fail: can\'t read from reg 0x%02X, errcode=%d\n"
                       ,"cp_read_byte",0x4b,0xb);
        uVar2 = 0;
      }
      else {
        uVar2 = uVar2 & 0x7f;
      }
      iVar3 = i2c_smbus_write_byte_data(uVar4,0xb,uVar2 | uVar1);
      if (iVar3 < 0) {
        __mca_log_info("[cp_sy6541]%s:%d i2c write byte fail: can\'t write to reg 0x%02X, errcode=%d\n"
                       ,"cp_write_byte",0x59,0xb,iVar3);
      }
      __mca_log_info("[cp_sy6541]%s:%d %s enable cp: %d\n","sy6541_enable_charge",0x134,
                     (long)param_1 + 0xe1,param_2 & 1);
    }
    else {
      __mca_log_err("[cp_sy6541]%s:%d sy6541_enable_charge: val[%02x] is not 0x20\n",
                    "sy6541_enable_charge",300,(long)param_1 + 0xe1);
      sy6541_init_device(param_1);
    }
    uVar1 = 0;
  }
  return uVar1;
}


/* ==== FUNC sy6541_dump_log_head @ 0010bf9c size=72 ==== */

int sy6541_dump_log_head(long param_1,char *param_2,int param_3)

{
  char *__format;
  int iVar1;
  
  iVar1 = 0;
  if (param_1 != 0) {
    __format = "cp_vusb cp_vbus cp_ibus cp_ibat cp_vbat cp_vout ";
    if (*(int *)(param_1 + 0x114) != 0) {
      __format = "cp_vusb1 cp_vbus1 cp_ibus1 cp_ibat1 cp_vbat1 cp_vout1 ";
    }
    iVar1 = snprintf(param_2,(long)param_3,__format);
  }
  return iVar1;
}


/* ==== FUNC sy6541_dump_log_context @ 0010bfe8 size=284 ==== */

void sy6541_dump_log_context(long param_1,char *param_2,int param_3)

{
  long lVar1;
  int iVar2;
  char *__format;
  ulong uVar3;
  ulong uVar4;
  ulong uVar5;
  ulong uVar6;
  ulong uVar7;
  uint local_4c;
  undefined8 local_48;
  uint local_40;
  uint local_3c;
  long local_38;
  
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  if (param_1 == 0) {
    __format = "%-8d%-8d%-8d%-8d%-8d";
    uVar3 = 0xffffffff;
    uVar4 = 0xffffffff;
    uVar5 = 0xffffffff;
    uVar6 = 0xffffffff;
    uVar7 = 0xffffffff;
  }
  else {
    local_3c = 0;
    local_40 = 0;
    local_48 = 0;
    local_4c = 0;
    cp_get_adc_data(param_1,1,&local_3c);
    cp_get_adc_data(param_1,2,&local_40);
    cp_get_adc_data(param_1,0,(long)&local_48 + 4);
    cp_get_adc_data(param_1,5,&local_48);
    cp_get_adc_data(param_1,4,&local_4c);
    uVar5 = local_48 >> 0x20;
    uVar3 = (ulong)local_40;
    uVar7 = (ulong)local_4c;
    uVar6 = local_48 & 0xffffffff;
    uVar4 = (ulong)local_3c;
    if (*(int *)(param_1 + 0x114) == 0) {
      __format = "%-8u%-8u%-8u%-8u%-8u";
    }
    else {
      __format = "%-9u%-9u%-9u%-9u%-9u";
    }
  }
  iVar2 = snprintf(param_2,(long)param_3,__format,uVar3,uVar4,uVar5,uVar6,uVar7);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(iVar2);
  }
  return;
}


/* ==== FUNC init_module @ 0010d6b4 size=44 ==== */

void init_module(void)

{
  i2c_register_driver(&__this_module,&sc8581_driver);
  return;
}


/* ==== FUNC cleanup_module @ 0010d6e4 size=36 ==== */

void cleanup_module(void)

{
  i2c_del_driver(&sc8581_driver);
  return;
}


/* THUNK __mca_log_err @ 0010f000 -> <EXTERNAL>::__mca_log_err */
/* THUNK scnprintf @ 0010f008 -> <EXTERNAL>::scnprintf */
/* THUNK i2c_smbus_read_byte_data @ 0010f010 -> <EXTERNAL>::i2c_smbus_read_byte_data */
/* THUNK __mca_log_info @ 0010f018 -> <EXTERNAL>::__mca_log_info */
/* THUNK fortify_panic @ 0010f020 -> <EXTERNAL>::fortify_panic */
/* THUNK strnlen @ 0010f028 -> <EXTERNAL>::strnlen */
/* THUNK kstrtoint @ 0010f030 -> <EXTERNAL>::kstrtoint */
/* THUNK i2c_smbus_write_byte_data @ 0010f038 -> <EXTERNAL>::i2c_smbus_write_byte_data */
/* THUNK i2c_register_driver @ 0010f040 -> <EXTERNAL>::i2c_register_driver */
/* THUNK mca_event_block_notify @ 0010f048 -> <EXTERNAL>::mca_event_block_notify */
/* THUNK mca_charge_mievent_report @ 0010f050 -> <EXTERNAL>::mca_charge_mievent_report */
/* THUNK init_timer_key @ 0010f058 -> <EXTERNAL>::init_timer_key */
/* THUNK mca_debugfs_create_group @ 0010f068 -> <EXTERNAL>::mca_debugfs_create_group */
/* THUNK platform_class_cp_register_ops @ 0010f070 -> <EXTERNAL>::platform_class_cp_register_ops */
/* THUNK mca_log_charge_log_register @ 0010f078 -> <EXTERNAL>::mca_log_charge_log_register */
/* THUNK devm_kmalloc @ 0010f080 -> <EXTERNAL>::devm_kmalloc */
/* THUNK mca_get_hwid_info @ 0010f088 -> <EXTERNAL>::mca_get_hwid_info */
/* THUNK mca_parse_dts_u32 @ 0010f090 -> <EXTERNAL>::mca_parse_dts_u32 */
/* THUNK of_get_named_gpio @ 0010f098 -> <EXTERNAL>::of_get_named_gpio */
/* THUNK mca_parse_dts_u32_array @ 0010f0a0 -> <EXTERNAL>::mca_parse_dts_u32_array */
/* THUNK of_find_property @ 0010f0a8 -> <EXTERNAL>::of_find_property */
/* THUNK devm_gpio_request @ 0010f0b0 -> <EXTERNAL>::devm_gpio_request */
/* THUNK msleep @ 0010f0b8 -> <EXTERNAL>::msleep */
/* THUNK gpiod_direction_output_raw @ 0010f0c0 -> <EXTERNAL>::gpiod_direction_output_raw */
/* THUNK gpio_to_desc @ 0010f0c8 -> <EXTERNAL>::gpio_to_desc */
/* THUNK i2c_smbus_read_i2c_block_data @ 0010f0d0 -> <EXTERNAL>::i2c_smbus_read_i2c_block_data */
/* THUNK __mca_log_debug @ 0010f0d8 -> <EXTERNAL>::__mca_log_debug */
/* THUNK i2c_smbus_read_word_data @ 0010f0e0 -> <EXTERNAL>::i2c_smbus_read_word_data */
/* THUNK gpiod_to_irq @ 0010f0e8 -> <EXTERNAL>::gpiod_to_irq */
/* THUNK request_threaded_irq @ 0010f0f0 -> <EXTERNAL>::request_threaded_irq */
/* THUNK pm_wakeup_dev_event @ 0010f0f8 -> <EXTERNAL>::pm_wakeup_dev_event */
/* THUNK irq_set_irq_wake @ 0010f100 -> <EXTERNAL>::irq_set_irq_wake */
/* THUNK queue_delayed_work_on @ 0010f108 -> <EXTERNAL>::queue_delayed_work_on */
/* THUNK __const_udelay @ 0010f110 -> <EXTERNAL>::__const_udelay */
/* THUNK snprintf @ 0010f118 -> <EXTERNAL>::snprintf */
/* THUNK device_set_wakeup_capable @ 0010f120 -> <EXTERNAL>::device_set_wakeup_capable */
/* THUNK device_wakeup_enable @ 0010f128 -> <EXTERNAL>::device_wakeup_enable */
/* THUNK i2c_del_driver @ 0010f130 -> <EXTERNAL>::i2c_del_driver */
/* THUNK memset @ 0010f140 -> <EXTERNAL>::memset */
/* THUNK memcpy @ 0010f148 -> <EXTERNAL>::memcpy */
/* THUNK __stack_chk_fail @ 0010f150 -> <EXTERNAL>::__stack_chk_fail */
