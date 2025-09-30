/********************************************************************************
* @author: LTS
* @date: 25-8-22  上午10:18
* @version: 1.0
* @description:
********************************************************************************/

#include "SuperCharge.h"
#include "MP4201.h"
#include "math.h"

extern hMP4201_t MP4201;

static void SuperCap_Charge_CC_Set(supercap_ctl_t *supercap_ctl, float i_oc_fault_limit_value, bool dir);
static void SuperCap_Charge_Constant_Power_Set(supercap_ctl_t *supercap_ctl);
static void capacitor_info_update(supercap_ctl_t *supercap_ctl, uint8_t count, bool state);
static void supercap_error_check(supercap_ctl_t *supercap_ctl);
static void SuperCap_Charge_Mode(supercap_ctl_t *supercap_ctl);
static void SuperCap_Discharge_Mode(supercap_ctl_t *supercap_ctl);
static void SuperCap_Stop_Mode(supercap_ctl_t *supercap_ctl);
static void SuperCap_Work_Mode_Set(supercap_ctl_t *supercap_ctl);
static void SuperCap_task_Init(supercap_ctl_t *supercap_ctl);

static void SuperCap_Charge_CC_Set(supercap_ctl_t *supercap_ctl, float i_oc_fault_limit_value, bool dir)
{
	// 充电
	if(dir == 1)
	{
	    if (i_oc_fault_limit_value < 0.2f)
	        i_oc_fault_limit_value = 0.2f;
	    else if (i_oc_fault_limit_value > 15.0f)
	        i_oc_fault_limit_value = 15.0f;
	    uint16_t i_oc_fault_limit_value_reg_val = (uint16_t)(i_oc_fault_limit_value * 20) & 0x01FF;
	    MP4201_WriteWord(supercap_ctl->MP4201_Device_Address, IIN_OC_FAULT_LIMIT_COMMAND_CODE, i_oc_fault_limit_value_reg_val);
	}
	// 放电
    else if (dir == 0)
	{
    	if (i_oc_fault_limit_value < 0.0f)
    		i_oc_fault_limit_value = 0.0f;
    	else if (i_oc_fault_limit_value > 15.0f)
    		i_oc_fault_limit_value = 15.0f;
    	uint16_t i_oc_fault_limit_value_reg_val = (uint16_t)(i_oc_fault_limit_value * 20) & 0x01FF;
    	MP4201_WriteWord(supercap_ctl->MP4201_Device_Address, IOUT_OC_FAULT_LIMIT_COMMAND_CODE, i_oc_fault_limit_value_reg_val);
	}
}

static void SuperCap_Charge_Constant_Power_Set(supercap_ctl_t *supercap_ctl)
{
    float charge_current = (float)supercap_ctl->power_limit / supercap_ctl->supercap_info.charge_voltage * 0.95f; // 留余量
	  // supercap_ctl->limit_current = charge_current; // test
    SuperCap_Charge_CC_Set(supercap_ctl, charge_current, 0x01);
}

static void capacitor_info_update(supercap_ctl_t *supercap_ctl, uint8_t count, bool state)
{
    float vin_average         = 0.0f;
    float iin_average         = 0.0f;
    float vout_average        = 0.0f;
    float iout_average        = 0.0f;
    float temperature_average = 0.0f;

    for (int i = 0; i < count; i++)
    {
        uint16_t vin         = 0;
        uint16_t iin         = 0;
        uint16_t vout        = 0;
        uint16_t iout        = 0;
        uint16_t temperature = 0;

        MP4201_ReadWord(supercap_ctl->MP4201_Device_Address, READ_VIN_COMMAND_CODE, &vin);
        MP4201_ReadWord(supercap_ctl->MP4201_Device_Address, READ_IIN_COMMAND_CODE, &iin);
        MP4201_ReadWord(supercap_ctl->MP4201_Device_Address, READ_VOUT_COMMAND_CODE, &vout);
        MP4201_ReadWord(supercap_ctl->MP4201_Device_Address, READ_IOUT_COMMAND_CODE, &iout);
        MP4201_ReadWord(supercap_ctl->MP4201_Device_Address, READ_TEMPERATURE_COMMAND_CODE, &temperature);

        // @todo 需要增加ina228的计算
        #ifdef LINEAR_INTERPOLATION_ENABLE
            vin_average 		+= (float)(vin & 0x3FF)  * CHARGE_VOLTAGE_GAIN + CHARGE_VOLTAGE_BIAS;
            iin_average    		+= (float)(iin & 0x3FF)  * CHARGE_CURRENT_GAIN + CHARGE_CURRENT_BIAS;
            vout_average 	    += (float)(vout & 0x3FF) * CAPACITOR_VOLTAGE_GAIN + CAPACITOR_VOLTAGE_BIAS;
            iout_average 	    += (float)(iout & 0x3FF) * CAPACITOR_CURRENT_GAIN + CAPACITOR_CURRENT_BIAS;
            temperature_average += -272.48f + 1.07f * (float)temperature;
        #endif

        #ifndef LINEAR_INTERPOLATION_ENABLE
            vin_average 		+= (float)(vin & 0x3FF) * 0.0832f;
            iin_average    		+= (float)(iin & 0x3FF) * 0.043f;
            vout_average 	    += (float)(vout & 0x3FF) * 0.0832f;
            iout_average 	    += (float)(iout & 0x3FF) * 0.043f;
            temperature_average += -272.48f + 1.07f * (float)temperature;
        #endif
        
        MP4201_Delay(1); //ADC转换一次1ms
    }

    vin_average         /= (float)count;
    iin_average         /= (float)count;
    vout_average        /= (float)count;
    iout_average 	      /= (float)count;
    temperature_average /= (float)count;
    
	if(state == 1)
	{
		supercap_ctl->supercap_info.charge_voltage  	  = vin_average;
		supercap_ctl->supercap_info.charge_current  	  = iin_average;
		supercap_ctl->supercap_info.capacitor_voltage     = vout_average;
		supercap_ctl->supercap_info.capacitor_current     = iout_average;
		supercap_ctl->supercap_info.ctl_board_temperature = temperature_average;
		supercap_ctl->supercap_info.capacitor_energy      = (float)(0.5 * SUPERCAPICTOR_FARAD * pow(vout_average, 2.0f));
	}
	else if(state == 0)
	{
		supercap_ctl->supercap_info.charge_voltage  	    = vout_average;
		supercap_ctl->supercap_info.charge_current  	    = iout_average;
		supercap_ctl->supercap_info.capacitor_voltage     = vin_average;
		supercap_ctl->supercap_info.capacitor_current     = iin_average;
		supercap_ctl->supercap_info.ctl_board_temperature = temperature_average;
		supercap_ctl->supercap_info.capacitor_energy      = (float)(0.5 * SUPERCAPICTOR_FARAD * pow(vin_average, 2.0f));
	}
}

__weak void supercap_error_callback(supercap_ctl_t *supercap_ctl)
{
	  MP4201_WriteWord(supercap_ctl->MP4201_Device_Address, IIN_OC_FAULT_LIMIT_COMMAND_CODE, 0x0A); // 限制恒流到0.5A
		//MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x00);
		supercap_ctl->supercap_error_code = 0x00;
		MP4201_SendByte(supercap_ctl->MP4201_Device_Address,CLEAR_FAULTS_COMMAND_CODE);
}

static void supercap_error_check(supercap_ctl_t *supercap_ctl)
{
    // 获取MP4201状态
    uint16_t status_word = 0;
    MP4201_ReadWord(supercap_ctl->MP4201_Device_Address, STATUS_WORD_COMMAND_CODE, &status_word);

    // @todo 确认一下短路判断条件
    if ((status_word & 0x04000) >> 13)
    {
        supercap_ctl->supercap_error_code |= SCP_ERROR;
        supercap_error_callback(supercap_ctl);
    }
    if ((status_word & 0x0800) >> 10)
    {
        supercap_ctl->supercap_error_code |= PG_ERROR;
        supercap_error_callback(supercap_ctl);
    }
    if ((status_word & 0x0004) >> 1)
    {
        supercap_ctl->supercap_error_code |= OTP_ERROR;
        supercap_error_callback(supercap_ctl);
    }
    if ((status_word & 0x0001))
    {
        supercap_ctl->supercap_error_code |= CRC_ERROR;
        supercap_error_callback(supercap_ctl);
    }

    if (supercap_ctl->supercap_info.capacitor_voltage > SUPERCAPICTOR_MAX_VOLTAGE * 1.04f)
    {
        supercap_ctl->supercap_error_code |= OVP_ERROR;
        supercap_error_callback(supercap_ctl);
    }

    // 大致判断一下是哪个上桥穿了，下桥需要自己赌一波
    if (supercap_ctl->supercap_info.charge_current > SUPERCAPICTOR_MAX_CURRENT * 1.3f && supercap_ctl->supercap_info.capacitor_current < SUPERCAPICTOR_MAX_CURRENT * 0.3f)
    {
        supercap_ctl->supercap_error_code |= FBSS_ERROR;
        supercap_error_callback(supercap_ctl);
    }
    else if (supercap_ctl->supercap_info.capacitor_current > SUPERCAPICTOR_MAX_CURRENT * 1.3f && supercap_ctl->supercap_info.charge_current < SUPERCAPICTOR_MAX_CURRENT * 0.3f)
    {
        supercap_ctl->supercap_error_code |= FBSS_ERROR;
        supercap_error_callback(supercap_ctl);
    }
		
		// 如果读不到电压或者母线电压不对（读不到电压建议断电重启）
		if(supercap_ctl->supercap_info.charge_voltage <= 10.0f && supercap_ctl->work_mode == FSBB_CHARGE_MODE)
		{
			  supercap_ctl->supercap_error_code |= FBSS_ERROR;
			  supercap_error_callback(supercap_ctl);
		}

}

static void SuperCap_Charge_Mode(supercap_ctl_t *supercap_ctl)
{
	if(supercap_ctl->last_work_mode != FSBB_CHARGE_MODE)
	{
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x00);
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, MFR_CTRL1_COMMAND_CODE, 0x8F);
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, MFR_CTRL3_COMMAND_CODE, 0x67);
		
		uint16_t vout_reg_val = (uint16_t)(SUPERCAPICTOR_MAX_VOLTAGE * 0.9f * 1000.0f / MP4201_INTERNAL_FEEDBACK_RATIO / 0.625f) & 0x0FFF;
		MP4201_WriteWord(supercap_ctl->MP4201_Device_Address, VOUT_COMMAND_COMMAND_CODE, vout_reg_val);
		MP4201_Delay(1000);
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x80);
		SuperCap_Charge_Constant_Power_Set(supercap_ctl);
		supercap_ctl->last_work_mode = supercap_ctl->work_mode;
		supercap_ctl->work_mode = FSBB_CHARGE_MODE;
	}
	else
	{
		SuperCap_Charge_Constant_Power_Set(supercap_ctl);
	}
}

static void SuperCap_Discharge_Mode(supercap_ctl_t *supercap_ctl)
{
	if(supercap_ctl->last_work_mode != FSBB_DISCHARGE_MODE)
	{
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x00);
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, MFR_CTRL1_COMMAND_CODE, 0x0F);
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, MFR_CTRL3_COMMAND_CODE, 0xA7);
		
		MP4201_WriteWord(supercap_ctl->MP4201_Device_Address, VOUT_COMMAND_COMMAND_CODE, 0x4B0);  //Vout = 24V
		MP4201_Delay(500);
		supercap_ctl->last_work_mode = supercap_ctl->work_mode;
		supercap_ctl->work_mode = FSBB_DISCHARGE_MODE;
		
		if (supercap_ctl->last_work_mode != FSBB_DISCHARGE_MODE)
			SuperCap_Charge_CC_Set(supercap_ctl, 15.0f, 0x00);
		MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x80);
    }
	
}

static void SuperCap_Stop_Mode(supercap_ctl_t *supercap_ctl)
{
	supercap_ctl->last_work_mode = supercap_ctl->work_mode;
    supercap_ctl->work_mode = FSBB_STOP_MODE;
	supercap_ctl->Isenable = false;
	MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x00);
}

static void SuperCap_Start_Mode(supercap_ctl_t *supercap_ctl)
{
	supercap_ctl->last_work_mode = supercap_ctl->work_mode;
    supercap_ctl->work_mode = FSBB_START_MODE;
	supercap_ctl->Isenable = true;
	MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x80);
}

static void SuperCap_Work_Mode_Set(supercap_ctl_t *supercap_ctl)
{
    switch (supercap_ctl->work_mode)
    {
        case 0:
            SuperCap_Discharge_Mode(supercap_ctl);
            break;
        case 1:
            SuperCap_Charge_Mode(supercap_ctl);
            break;
		case 2:
			SuperCap_Stop_Mode(supercap_ctl);
            break;
		case 3:
			SuperCap_Start_Mode(supercap_ctl);
            break;

    }
}

static void SuperCap_task_Init(supercap_ctl_t *supercap_ctl)
{
    // 初始化地址
    supercap_ctl->canid                 = 0x100;
    supercap_ctl->MP4201_Device_Address = MP4201_ADDR;
    supercap_ctl->power_limit           = 0x60;
    supercap_ctl->supercap_error_code   = 0x00; 
    supercap_ctl->work_mode             = FSBB_START_MODE;
	  supercap_ctl->Isenable              = false;

    MP4201_Delay(200); // 上电时候容易有时序问题 需要等一段时间通信，不然容易出现一些难以理解的问题！！！

    // 关闭输出
    MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, OPERATION_COMMAND_CODE, 0x00);

    // 配置MFR_CTR1 功能
    MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, MFR_CTRL1_COMMAND_CODE, 0x8F);

    // 配置MFR_CTR3 功能
    MP4201_WriteByte(supercap_ctl->MP4201_Device_Address, MFR_CTRL3_COMMAND_CODE, 0x67);

    // 配置输出电压
    uint16_t vout_reg_val = (uint16_t)(SUPERCAPICTOR_MAX_VOLTAGE * 0.9f * 1000.0f / MP4201_INTERNAL_FEEDBACK_RATIO / 0.625f) & 0x0FFF;
    MP4201_WriteWord(supercap_ctl->MP4201_Device_Address,VOUT_COMMAND_COMMAND_CODE,vout_reg_val);

    // 配置阈值电压
    uint16_t vin_reg_thld_value_reg_val = (uint16_t)(SUPERCAPICTOR_MAX_VOLTAGE * 1.05 * 1000.0f / MP4201_INTERNAL_FEEDBACK_RATIO / 0.625f) & 0x0FFF;
    MP4201_WriteWord(supercap_ctl->MP4201_Device_Address, VIN_REG_THLD_COMMAND_CODE, vin_reg_thld_value_reg_val);

    // 配置充电电流 默认0.1A 等后续接收到报文再调整
    SuperCap_Charge_CC_Set(supercap_ctl, 2.0f, 0x01);
}

void SuperCap_task(supercap_ctl_t *supercap_ctl)
{
    SuperCap_task_Init(supercap_ctl);
  	SuperCap_Work_Mode_Set(supercap_ctl);
  	supercap_ctl->last_work_mode = supercap_ctl->work_mode;
    supercap_ctl->work_mode = FSBB_CHARGE_MODE;
    for (;;)
    {
        capacitor_info_update(supercap_ctl, 5, supercap_ctl->work_mode);
        supercap_error_check(supercap_ctl);
        SuperCap_Work_Mode_Set(supercap_ctl);
		    HAL_Delay(50);
			  //get_mp4201_all_info(&MP4201);
			  get_mp4201_all_read_data_info(&MP4201, 5);
    }
}





