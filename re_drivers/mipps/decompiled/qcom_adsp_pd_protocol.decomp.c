/* ==== FUNC adsp_pd_protocol_get_pps_max_power @ 0010098c size=44 ==== */

void adsp_pd_protocol_get_pps_max_power(undefined8 param_1)

{
  mca_adsp_glink_write_prop(0x2101e,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_select_pps_pdo @ 001009bc size=180 ==== */

void adsp_pd_protocol_select_pps_pdo(uint param_1,uint param_2)

{
  long lVar1;
  uint local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  __mca_log_info("[qcom_adsp_pd]%s:%d vbus_mv: %d, ibus_ma: %d","adsp_pd_protocol_select_pps_pdo",
                 0x46,param_1,param_2);
  local_2c = param_2 / 0x32 | param_1 / 0x14 << 0x10;
  mca_adsp_glink_write_prop(0x2101a,&local_2c,4);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_get_pps_ptf @ 00100a74 size=44 ==== */

void adsp_pd_protocol_get_pps_ptf(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21028,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_set_fixed_pd_volt @ 00100aa4 size=172 ==== */

void adsp_pd_protocol_set_fixed_pd_volt(undefined4 param_1,long param_2)

{
  long lVar1;
  undefined8 uVar2;
  undefined4 local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_2c = param_1;
  __mca_log_info("[qcom_adsp_pd]%s:%d vbus_mv: %d","adsp_pd_protocol_set_fixed_pd_volt",0x57,param_1
                );
  if (*(int *)(param_2 + 0x40) == 0) {
    uVar2 = mca_adsp_glink_write_prop(0x2101b,&local_2c,4);
  }
  else {
    __mca_log_err("[qcom_adsp_pd]%s:%d pd verify processing, won\'t set fixed pd volt\n",
                  "adsp_pd_protocol_set_fixed_pd_volt",0x59);
    uVar2 = 0;
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar2);
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_set_gear_shift @ 00100b54 size=92 ==== */

void adsp_pd_protocol_set_gear_shift(undefined4 param_1)

{
  long lVar1;
  undefined4 local_1c;
  long local_18;
  
  lVar1 = sp_el0;
  local_18 = *(long *)(lVar1 + 0x620);
  local_1c = param_1;
  mca_adsp_glink_write_prop(0x2102b,&local_1c,4);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_18) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_get_pps_max_cur @ 00100bb4 size=44 ==== */

void adsp_pd_protocol_get_pps_max_cur(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21016,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_pps_status @ 00100be4 size=148 ==== */

void adsp_pd_protocol_get_pps_status(int *param_1,int *param_2)

{
  long lVar1;
  int iVar2;
  uint local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_2c = 0;
  iVar2 = mca_adsp_glink_read_prop(0x2101c,&local_2c,4);
  if (iVar2 == 0) {
    *param_2 = (local_2c & 0xffff) * 0x32;
    *param_1 = (local_2c >> 0x10) * 0x14;
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_set_pd_active @ 00100c7c size=28 ==== */

undefined8 adsp_pd_protocol_set_pd_active(undefined4 param_1,long param_2)

{
  if (param_2 == 0) {
    return 0xffffffff;
  }
  *(undefined4 *)(param_2 + 8) = param_1;
  return 0;
}


/* ==== FUNC adsp_pd_protocol_get_pd_active @ 00100c9c size=32 ==== */

undefined8 adsp_pd_protocol_get_pd_active(undefined4 *param_1,long param_2)

{
  if (param_2 == 0) {
    return 0xffffffff;
  }
  *param_1 = *(undefined4 *)(param_2 + 8);
  return 0;
}


/* ==== FUNC adsp_pd_protocol_get_pps_apdo_max @ 00100cc0 size=44 ==== */

void adsp_pd_protocol_get_pps_apdo_max(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21017,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_pd_type @ 00100cf0 size=168 ==== */

void adsp_pd_protocol_get_pd_type(undefined4 *param_1,long param_2)

{
  long lVar1;
  undefined8 uVar2;
  undefined4 uVar3;
  int local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_2c = 0;
  if (param_2 == 0) {
    uVar2 = 0xffffffff;
  }
  else {
    uVar2 = mca_adsp_glink_read_prop(0x2000c,&local_2c,4);
    if ((int)uVar2 == 0) {
      if (local_2c == 0xb) {
        uVar3 = 0xb;
        if (*(int *)(param_2 + 0xc) != 0) {
          uVar3 = 0xc;
        }
      }
      else {
        uVar3 = 0;
      }
      uVar2 = 0;
      *param_1 = uVar3;
    }
  }
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar2);
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_get_typec_mode @ 00100d9c size=44 ==== */

void adsp_pd_protocol_get_typec_mode(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21018,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_typec_cc_orientation @ 00100dcc size=44 ==== */

void adsp_pd_protocol_get_typec_cc_orientation(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21019,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_adapter_id @ 00100dfc size=44 ==== */

void adsp_pd_protocol_get_adapter_id(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x2100f,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_usb_vendor_id @ 00100e2c size=44 ==== */

void adsp_pd_protocol_get_usb_vendor_id(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21010,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_product_vdo @ 00100e5c size=44 ==== */

void adsp_pd_protocol_get_product_vdo(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21011,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_adapter_svid @ 00100e8c size=44 ==== */

void adsp_pd_protocol_get_adapter_svid(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21012,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_has_dp @ 00100ebc size=44 ==== */

void adsp_pd_protocol_get_has_dp(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21021,param_1,1);
  return;
}


/* ==== FUNC adsp_pd_protocol_request_vdm_cmd @ 00100eec size=572 ==== */

undefined8 adsp_pd_protocol_request_vdm_cmd(int param_1,uint *param_2,uint param_3)

{
  uint uVar1;
  uint uVar2;
  undefined8 uVar3;
  undefined4 uVar4;
  
  if (param_2 == (uint *)0x0) {
    return 0xffffffff;
  }
  uVar4 = 0x21003;
  __mca_log_info("[qcom_adsp_pd]%s:%d data_len=%d, cmd=%d, data=%d\n",
                 "adsp_pd_protocol_request_vdm_cmd",0x102,param_3,param_1,*param_2);
  if (param_1 < 200) {
    switch(param_1) {
    case 1:
      break;
    case 2:
      uVar4 = 0x21004;
      break;
    case 3:
      uVar4 = 0x21005;
      break;
    case 4:
      if (param_3 < 4) {
        uVar4 = 0;
      }
      else {
        uVar1 = (*param_2 & 0xff00ff00) >> 8 | (*param_2 & 0xff00ff) << 8;
        uVar2 = (param_2[1] & 0xff00ff00) >> 8 | (param_2[1] & 0xff00ff) << 8;
        *param_2 = uVar1 >> 0x10 | uVar1 << 0x10;
        param_2[1] = uVar2 >> 0x10 | uVar2 << 0x10;
        uVar1 = (param_2[2] & 0xff00ff00) >> 8 | (param_2[2] & 0xff00ff) << 8;
        uVar2 = (param_2[3] & 0xff00ff00) >> 8 | (param_2[3] & 0xff00ff) << 8;
        param_2[2] = uVar1 >> 0x10 | uVar1 << 0x10;
        param_2[3] = uVar2 >> 0x10 | uVar2 << 0x10;
        __mca_log_info("[qcom_adsp_pd]%s:%d SESSION_SEED:data = 0x%x 0x%x 0x%x 0x%x\n",
                       "adsp_pd_protocol_request_vdm_cmd",0x113);
        uVar4 = 0x21006;
      }
      break;
    case 5:
      if (param_3 < 4) {
        return 0xffffffff;
      }
      uVar1 = (*param_2 & 0xff00ff00) >> 8 | (*param_2 & 0xff00ff) << 8;
      uVar2 = (param_2[1] & 0xff00ff00) >> 8 | (param_2[1] & 0xff00ff) << 8;
      *param_2 = uVar1 >> 0x10 | uVar1 << 0x10;
      param_2[1] = uVar2 >> 0x10 | uVar2 << 0x10;
      uVar1 = (param_2[2] & 0xff00ff00) >> 8 | (param_2[2] & 0xff00ff) << 8;
      uVar2 = (param_2[3] & 0xff00ff00) >> 8 | (param_2[3] & 0xff00ff) << 8;
      param_2[2] = uVar1 >> 0x10 | uVar1 << 0x10;
      param_2[3] = uVar2 >> 0x10 | uVar2 << 0x10;
      __mca_log_info("[qcom_adsp_pd]%s:%d AUTHENTICATION:data =  0x%x 0x%x 0x%x 0x%x\n",
                     "adsp_pd_protocol_request_vdm_cmd",0x11b);
      uVar4 = 0x21007;
      break;
    case 6:
      uVar4 = 0x21008;
      break;
    case 7:
      uVar4 = 0x21009;
      break;
    case 8:
      if (param_3 < 4) {
        return 0xffffffff;
      }
      uVar1 = (*param_2 & 0xff00ff00) >> 8 | (*param_2 & 0xff00ff) << 8;
      uVar2 = (param_2[1] & 0xff00ff00) >> 8 | (param_2[1] & 0xff00ff) << 8;
      *param_2 = uVar1 >> 0x10 | uVar1 << 0x10;
      param_2[1] = uVar2 >> 0x10 | uVar2 << 0x10;
      uVar1 = (param_2[2] & 0xff00ff00) >> 8 | (param_2[2] & 0xff00ff) << 8;
      uVar2 = (param_2[3] & 0xff00ff00) >> 8 | (param_2[3] & 0xff00ff) << 8;
      param_2[2] = uVar1 >> 0x10 | uVar1 << 0x10;
      param_2[3] = uVar2 >> 0x10 | uVar2 << 0x10;
      __mca_log_info("[qcom_adsp_pd]%s:%d REVERSE_AUTHEN:data = %d\n",
                     "adsp_pd_protocol_request_vdm_cmd",0x123);
      __mca_log_info("[qcom_adsp_pd]%s:%d REVERSE_AUTHEN:data = %d\n",
                     "adsp_pd_protocol_request_vdm_cmd",0x123,param_2[1]);
      __mca_log_info("[qcom_adsp_pd]%s:%d REVERSE_AUTHEN:data = %d\n",
                     "adsp_pd_protocol_request_vdm_cmd",0x123,param_2[2]);
      __mca_log_info("[qcom_adsp_pd]%s:%d REVERSE_AUTHEN:data = %d\n",
                     "adsp_pd_protocol_request_vdm_cmd",0x123,param_2[3]);
      uVar4 = 0x2100a;
      break;
    default:
      goto switchD_00100f68_default;
    }
  }
  else {
    if (param_1 == 200) {
      uVar4 = 0x2100d;
      goto switchD_00100f68_caseD_1;
    }
    if (param_1 == 0xfe) {
      uVar4 = 0x2100b;
      goto switchD_00100f68_caseD_1;
    }
    if (param_1 == 0xff) {
      uVar4 = 0x2100c;
      goto switchD_00100f68_caseD_1;
    }
switchD_00100f68_default:
    _printk(&DAT_00100406,param_1);
  }
switchD_00100f68_caseD_1:
  uVar3 = mca_adsp_glink_write_prop(uVar4,param_2,param_3);
  return uVar3;
}


/* ==== FUNC adsp_pd_protocol_get_vdm_cmd @ 0010112c size=324 ==== */

int adsp_pd_protocol_get_vdm_cmd(undefined4 *param_1,long param_2)

{
  long lVar1;
  int iVar2;
  undefined8 uVar3;
  ulong local_48;
  ulong local_40;
  long local_38;
  
  lVar1 = sp_el0;
  local_38 = *(long *)(lVar1 + 0x620);
  local_48 = 0;
  local_40 = 0;
  if (param_2 == 0) {
    iVar2 = -1;
    goto switchD_001011c0_caseD_4;
  }
  iVar2 = mca_adsp_glink_read_prop(0x21015,param_1,4);
  if (iVar2 != 0) goto switchD_001011c0_caseD_4;
  __mca_log_info("[qcom_adsp_pd]%s:%d current uvdm_state: %d\n","adsp_pd_protocol_get_vdm_cmd",0x14b
                 ,*param_1);
  switch(*param_1) {
  case 1:
    uVar3 = 0x21003;
    break;
  case 2:
    param_2 = param_2 + 8;
    uVar3 = 0x21004;
    break;
  case 3:
    param_2 = param_2 + 4;
    uVar3 = 0x21005;
    break;
  default:
    goto switchD_001011c0_caseD_4;
  case 5:
    iVar2 = mca_adsp_glink_read_prop(0x21007,&local_48,0x10);
    *(ulong *)(param_2 + 0x30) = local_48 & 0xffffffff;
    *(ulong *)(param_2 + 0x38) = local_48 >> 0x20;
    *(ulong *)(param_2 + 0x40) = local_40 & 0xffffffff;
    *(ulong *)(param_2 + 0x48) = local_40 >> 0x20;
    __mca_log_info("[qcom_adsp_pd]%s:%d get auth data[0]=%u, data[1]=%u, data[2]=%u, data[3]=%u",
                   "adsp_pd_protocol_get_vdm_cmd",0x161);
    goto switchD_001011c0_caseD_4;
  }
  iVar2 = mca_adsp_glink_read_prop(uVar3,param_2,4);
switchD_001011c0_caseD_4:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_38) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return iVar2;
}


/* ==== FUNC adsp_pd_protocol_get_data_role @ 00101274 size=152 ==== */

undefined4 adsp_pd_protocol_get_data_role(undefined1 *param_1)

{
  long lVar1;
  undefined4 uVar2;
  uint local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  local_2c = 1;
  uVar2 = mca_adsp_glink_read_prop(0x2100d,&local_2c,4);
  *param_1 = (char)local_2c;
  __mca_log_info("[qcom_adsp_pd]%s:%d get data_role: %d\n","adsp_pd_protocol_get_data_role",0x17c,
                 local_2c & 0xff);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return uVar2;
}


/* ==== FUNC adsp_pd_protocol_get_current_state @ 00101310 size=256 ==== */

void adsp_pd_protocol_get_current_state(undefined8 param_1,int param_2)

{
  long lVar1;
  undefined8 uVar2;
  char *pcVar3;
  int local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  if (param_2 < 0x40) {
    uVar2 = 0xffffffff;
    goto LAB_001013e4;
  }
  local_2c = 0;
  uVar2 = mca_adsp_glink_read_prop(0x2100e,&local_2c,4);
  if ((int)uVar2 != 0) goto LAB_001013e4;
  if (local_2c == 2) {
    pcVar3 = "SNK_Ready";
LAB_0010138c:
    uVar2 = 10;
  }
  else if (local_2c == 1) {
    pcVar3 = "SNK_STARTUP";
    uVar2 = 0xc;
  }
  else {
    if (local_2c == 0) {
      pcVar3 = "SRC_Ready";
      goto LAB_0010138c;
    }
    pcVar3 = "UNKNOWN";
    uVar2 = 8;
  }
  strscpy(param_1,pcVar3,uVar2);
  __mca_log_info("[qcom_adsp_pd]%s:%d get current_state: %u => %s\n",
                 "adsp_pd_protocol_get_current_state",0xe7,local_2c,param_1);
  uVar2 = 0;
LAB_001013e4:
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail(uVar2);
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_get_pdos @ 00101414 size=168 ==== */

int adsp_pd_protocol_get_pdos(long param_1,uint param_2)

{
  int iVar1;
  ulong uVar2;
  undefined4 *puVar3;
  
  iVar1 = mca_adsp_glink_read_prop(0x21014,param_1,param_2 * 0xc);
  if ((0 < (int)param_2) && (iVar1 == 0)) {
    uVar2 = 0;
    puVar3 = (undefined4 *)(param_1 + 8);
    do {
      __mca_log_info("[qcom_adsp_pd]%s:%d pdo[%d] min_volt: %d, max_volt: %d, max_current: %d\n",
                     "adsp_pd_protocol_get_pdos",0xa7,uVar2 & 0xffffffff,puVar3[-2],puVar3[-1],
                     *puVar3);
      uVar2 = uVar2 + 1;
      puVar3 = puVar3 + 3;
    } while (param_2 != uVar2);
  }
  return iVar1;
}


/* ==== FUNC adsp_pd_protocol_set_verify_process @ 001014c0 size=124 ==== */

void adsp_pd_protocol_set_verify_process(undefined4 param_1,long param_2)

{
  long lVar1;
  undefined4 local_1c;
  long local_18;
  
  lVar1 = sp_el0;
  local_18 = *(long *)(lVar1 + 0x620);
  *(undefined4 *)(param_2 + 0x40) = param_1;
  local_1c = param_1;
  __mca_log_err("[qcom_adsp_pd]%s:%d verify_process: %d","adsp_pd_protocol_set_verify_process",0x90,
                param_1);
  mca_adsp_glink_write_prop(0x21002,&local_1c,4);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_18) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC adsp_pd_protocol_get_verify_process @ 00101540 size=44 ==== */

void adsp_pd_protocol_get_verify_process(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21002,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_set_pd_verifed @ 00101570 size=168 ==== */

undefined8 adsp_pd_protocol_set_pd_verifed(undefined4 param_1,long param_2)

{
  long lVar1;
  undefined4 local_2c;
  long local_28;
  
  lVar1 = sp_el0;
  local_28 = *(long *)(lVar1 + 0x620);
  *(undefined4 *)(param_2 + 0xc) = param_1;
  local_2c = param_1;
  mca_adsp_glink_write_prop(0x21013,&local_2c,4);
  mca_adsp_glink_read_prop(0x2100b,param_2 + 0x44,4);
  __mca_log_err("[qcom_adsp_pd]%s:%d set pd_verifed: %d, support_keep_pdo: %d\n",
                "adsp_pd_protocol_set_pd_verifed",0x188,local_2c,*(undefined4 *)(param_2 + 0x44));
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_28) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return 0;
}


/* ==== FUNC adsp_pd_protocol_get_pd_verifed @ 0010161c size=80 ==== */

undefined8 adsp_pd_protocol_get_pd_verifed(undefined4 *param_1,long param_2)

{
  __mca_log_info("[qcom_adsp_pd]%s:%d get verifed %d\n","adsp_pd_protocol_get_pd_verifed",400,
                 *(undefined4 *)(param_2 + 0xc));
  *param_1 = *(undefined4 *)(param_2 + 0xc);
  return 0;
}


/* ==== FUNC adsp_pd_protocol_get_cid_status @ 00101670 size=44 ==== */

void adsp_pd_protocol_get_cid_status(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21022,param_1,1);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_otg_plugin_status @ 001016a0 size=44 ==== */

void adsp_pd_protocol_get_otg_plugin_status(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21023,param_1,1);
  return;
}


/* ==== FUNC adsp_protocol_set_cc_toggle @ 001016d0 size=120 ==== */

void adsp_protocol_set_cc_toggle(byte param_1)

{
  long lVar1;
  byte local_1c [4];
  long local_18;
  
  lVar1 = sp_el0;
  local_18 = *(long *)(lVar1 + 0x620);
  local_1c[0] = param_1;
  __mca_log_info("[qcom_adsp_pd]%s:%d set cc toggle: 0x%2x\n","adsp_protocol_set_cc_toggle",0x1d3,
                 param_1 & 1);
  mca_adsp_glink_write_prop(0x21024,local_1c,1);
  lVar1 = sp_el0;
  if (*(long *)(lVar1 + 0x620) != local_18) {
                    /* WARNING: Subroutine does not return */
    __stack_chk_fail();
  }
  return;
}


/* ==== FUNC adsp_protocol_get_cc_toggle @ 0010174c size=44 ==== */

void adsp_protocol_get_cc_toggle(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21024,param_1,1);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_snk_src_mode @ 0010177c size=44 ==== */

void adsp_pd_protocol_get_snk_src_mode(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21025,param_1,4);
  return;
}


/* ==== FUNC adsp_protocol_get_cc_status @ 001017ac size=44 ==== */

void adsp_protocol_get_cc_status(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21026,param_1,1);
  return;
}


/* ==== FUNC adsp_protocol_get_cc_short_vbus @ 001017dc size=44 ==== */

void adsp_protocol_get_cc_short_vbus(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21027,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_suspend_support_status @ 0010180c size=44 ==== */

void adsp_pd_protocol_get_suspend_support_status(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x21029,param_1,1);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_zimi_cypress_flag @ 0010183c size=44 ==== */

void adsp_pd_protocol_get_zimi_cypress_flag(undefined8 param_1)

{
  mca_adsp_glink_read_prop(0x2102a,param_1,4);
  return;
}


/* ==== FUNC adsp_pd_protocol_get_support_keep_pdo @ 0010186c size=20 ==== */

undefined8 adsp_pd_protocol_get_support_keep_pdo(undefined4 *param_1,long param_2)

{
  *param_1 = *(undefined4 *)(param_2 + 0x44);
  return 0;
}


/* ==== FUNC adsp_pd_protocol_probe @ 00101884 size=196 ==== */

int adsp_pd_protocol_probe(long param_1)

{
  int iVar1;
  long *plVar2;
  char *pcVar3;
  undefined8 uVar4;
  
  plVar2 = (long *)devm_kmalloc(param_1 + 0x10,0x48,0xdc0);
  if (plVar2 == (long *)0x0) {
    iVar1 = -0xc;
  }
  else {
    *plVar2 = param_1 + 0x10;
    iVar1 = protocol_class_pd_register_ops(0,0x100000,plVar2);
    if (iVar1 == 0) {
      plVar2[2] = (long)adsp_pd_protocol_event_cb;
      mca_event_block_notify_register();
      plVar2[5] = (long)adsp_pd_protocol_abnormal_cb;
      mca_event_block_notify_register(5,plVar2 + 5);
      pcVar3 = "[qcom_adsp_pd]%s:%d probe ok\n";
      uVar4 = 0x251;
    }
    else {
      pcVar3 = "[qcom_adsp_pd]%s:%d register ops fail\n";
      uVar4 = 0x247;
    }
    __mca_log_err(pcVar3,"adsp_pd_protocol_probe",uVar4);
  }
  return iVar1;
}


/* ==== FUNC adsp_pd_protocol_remove @ 0010194c size=8 ==== */

undefined8 adsp_pd_protocol_remove(void)

{
  return 0;
}


/* ==== FUNC adsp_pd_protocol_shutdown @ 00101958 size=4 ==== */

void adsp_pd_protocol_shutdown(void)

{
  return;
}


/* ==== FUNC adsp_pd_protocol_event_cb @ 00101960 size=28 ==== */

undefined8 adsp_pd_protocol_event_cb(long param_1,long param_2)

{
  if (param_2 == 0) {
    *(undefined4 *)(param_1 + -4) = 0;
    *(undefined8 *)(param_1 + 0x30) = 0;
    return 0;
  }
  return 0;
}


/* ==== FUNC adsp_pd_protocol_abnormal_cb @ 00101980 size=20 ==== */

undefined8 adsp_pd_protocol_abnormal_cb(long param_1,long param_2)

{
  if (param_2 == 0x33) {
    *(undefined4 *)(param_1 + -0x1c) = 0;
  }
  return 0;
}


/* ==== FUNC init_module @ 0010212c size=44 ==== */

void init_module(void)

{
  __platform_driver_register(&adsp_pd_protocol_driver,&__this_module);
  return;
}


/* ==== FUNC cleanup_module @ 0010215c size=36 ==== */

void cleanup_module(void)

{
  platform_driver_unregister(&adsp_pd_protocol_driver);
  return;
}


/* THUNK mca_adsp_glink_write_prop @ 00103000 -> <EXTERNAL>::mca_adsp_glink_write_prop */
/* THUNK __mca_log_info @ 00103008 -> <EXTERNAL>::__mca_log_info */
/* THUNK mca_adsp_glink_read_prop @ 00103010 -> <EXTERNAL>::mca_adsp_glink_read_prop */
/* THUNK __mca_log_err @ 00103018 -> <EXTERNAL>::__mca_log_err */
/* THUNK _printk @ 00103020 -> <EXTERNAL>::_printk */
/* THUNK strscpy @ 00103028 -> <EXTERNAL>::strscpy */
/* THUNK __platform_driver_register @ 00103030 -> <EXTERNAL>::__platform_driver_register */
/* THUNK protocol_class_pd_register_ops @ 00103038 -> <EXTERNAL>::protocol_class_pd_register_ops */
/* THUNK mca_event_block_notify_register @ 00103040 -> <EXTERNAL>::mca_event_block_notify_register */
/* THUNK devm_kmalloc @ 00103048 -> <EXTERNAL>::devm_kmalloc */
/* THUNK platform_driver_unregister @ 00103050 -> <EXTERNAL>::platform_driver_unregister */
/* THUNK __stack_chk_fail @ 00103058 -> <EXTERNAL>::__stack_chk_fail */
