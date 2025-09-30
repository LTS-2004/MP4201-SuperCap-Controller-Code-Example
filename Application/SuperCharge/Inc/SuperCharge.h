/********************************************************************************
* @author: LTS
* @date: 25-8-22  上午10:18
* @version: 1.0
* @description:
********************************************************************************/

#ifndef __SUPERCAP_H
#define __SUPERCAP_H

/******************是否启用线性补偿*****************/
// #define LINEAR_INTERPOLATION_ENABLE

#define SUPERCAPICTOR_FARAD 4.54f           //超级电容组总容值
#define SUPERCAPICTOR_MAX_VOLTAGE 29.15f    //超级电容组最大耐压
#define SUPERCAPICTOR_MAX_CURRENT  15.0f    //超级电容组限制放电最大电流

#include <stdbool.h>
#include <stdint.h>
#include "Linear_Interpolation.h"
#include "MP4201.h"

#define SCP_ERROR 0b00000001
#define PG_ERROR  0b00000010
#define CRC_ERROR 0b00000100
#define OTP_ERROR 0b00001000
#define OVP_ERROR 0b00010000
#define UVP_ERROR 0b00100000
#define FBSS_ERROR 0b01000000




typedef struct {
    float charge_voltage;
    float charge_current;

    float capacitor_voltage;
    float capacitor_current;
    float capacitor_energy;

    float chassis_voltage;
    float chassis_current;

    float ctl_board_temperature;
}supercap_info_t;

typedef struct {

}supercap_error_t;

typedef enum {
    FSBB_DISCHARGE_MODE = 0x00,
    FSBB_CHARGE_MODE    = 0x01,
	  FSBB_STOP_MODE      = 0x02,
	  FSBB_START_MODE     = 0x03,
}FSBB_Work_Mode_e;

typedef struct {
    uint16_t  canid;
	  bool Isenable;
    uint8_t  MP4201_Device_Address;
    uint8_t  supercap_error_code;
    uint16_t power_limit; //功率限制
    FSBB_Work_Mode_e work_mode;
    FSBB_Work_Mode_e last_work_mode;
    supercap_info_t supercap_info; // 电流、电压读取
	  // float limit_current; // test

}supercap_ctl_t;

void SuperCap_task(supercap_ctl_t *supercap_ctl);

#endif //__SUPERCAP_H
