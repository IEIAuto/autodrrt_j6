#include "leopard_camera_param.h"
using namespace std;

#define HC_CRC_MODE_HWCRC	0x01u
#define HC_CRC_MODE_SWCRC	0x02u
#define  _CHECK_CMD_CRC	{if ((status == E_HC_STATUS_HWCRC_ERR) ||(status == E_HC_STATUS_SWCRC_ERR))\
{\
	/*printf("CRC check fail!\n");*/\
	return 0;\
}}

#define  _CHECK_CMD_ERR	{if (status == E_HC_STATUS_ERR)\
{\
	/*printf("cmd fail(0x55)!\n");*/\
	return 0;\
}}

#define CMD_SERIAL_FLASH_PROTECT				(0x30)
#define CMD_SERIAL_FLASH_ERASE					(0x31)
#define CMD_SERIAL_FLASH_PAGE_PROGRAME		(0x32)
#define CMD_SERIAL_FLASH_READ						(0x33)
#define CMD_SERIAL_FLASH_STA_GET				(0x35)
#define CMD_SERIAL_FLASH_STA_SET				(0x36)

#define HC_OUT_BUF_REG (0x3C00)
#define HC_STATUS_REG (HC_OUT_BUF_REG+0x06)
#define HC_OUT_DAT_REG (HC_OUT_BUF_REG+0x07)

typedef enum E_CMD_STATUS
{
       E_HC_STATUS_DONE   = (0x99u),     //cmd been done
       E_HC_STATUS_DOING  = (0x88u),
       E_HC_STATUS_ERR              = (0x55u),
       E_HC_STATUS_HWCRC_ERR = (0x44u),
       E_HC_STATUS_SWCRC_ERR = (0x33u),
       E_HC_STATUS_SEQ_ERR      = (0x22u),
       E_HC_STATUS_TIMEOUT_ERR     = (0x11u),
       E_HC_STATUS_RESET    = (0x00u)
}e_cmd_status;

static unsigned short CRC_INITIAL_VALUE = 0xffff;  
static unsigned int g_crc_mode = HC_CRC_MODE_HWCRC;
/** CRC table for the CRC-16. The poly is 0x8005 (x^16 + x^15 + x^2 + 1) */
static unsigned short const crc16_8005_table_revert[256] = {
	0x0000, 0xC0C1, 0xC181, 0x0140, 0xC301, 0x03C0, 0x0280, 0xC241,
	0xC601, 0x06C0, 0x0780, 0xC741, 0x0500, 0xC5C1, 0xC481, 0x0440,
	0xCC01, 0x0CC0, 0x0D80, 0xCD41, 0x0F00, 0xCFC1, 0xCE81, 0x0E40,
	0x0A00, 0xCAC1, 0xCB81, 0x0B40, 0xC901, 0x09C0, 0x0880, 0xC841,
	0xD801, 0x18C0, 0x1980, 0xD941, 0x1B00, 0xDBC1, 0xDA81, 0x1A40,
	0x1E00, 0xDEC1, 0xDF81, 0x1F40, 0xDD01, 0x1DC0, 0x1C80, 0xDC41,
	0x1400, 0xD4C1, 0xD581, 0x1540, 0xD701, 0x17C0, 0x1680, 0xD641,
	0xD201, 0x12C0, 0x1380, 0xD341, 0x1100, 0xD1C1, 0xD081, 0x1040,
	0xF001, 0x30C0, 0x3180, 0xF141, 0x3300, 0xF3C1, 0xF281, 0x3240,
	0x3600, 0xF6C1, 0xF781, 0x3740, 0xF501, 0x35C0, 0x3480, 0xF441,
	0x3C00, 0xFCC1, 0xFD81, 0x3D40, 0xFF01, 0x3FC0, 0x3E80, 0xFE41,
	0xFA01, 0x3AC0, 0x3B80, 0xFB41, 0x3900, 0xF9C1, 0xF881, 0x3840,
	0x2800, 0xE8C1, 0xE981, 0x2940, 0xEB01, 0x2BC0, 0x2A80, 0xEA41,
	0xEE01, 0x2EC0, 0x2F80, 0xEF41, 0x2D00, 0xEDC1, 0xEC81, 0x2C40,
	0xE401, 0x24C0, 0x2580, 0xE541, 0x2700, 0xE7C1, 0xE681, 0x2640,
	0x2200, 0xE2C1, 0xE381, 0x2340, 0xE101, 0x21C0, 0x2080, 0xE041,
	0xA001, 0x60C0, 0x6180, 0xA141, 0x6300, 0xA3C1, 0xA281, 0x6240,
	0x6600, 0xA6C1, 0xA781, 0x6740, 0xA501, 0x65C0, 0x6480, 0xA441,
	0x6C00, 0xACC1, 0xAD81, 0x6D40, 0xAF01, 0x6FC0, 0x6E80, 0xAE41,
	0xAA01, 0x6AC0, 0x6B80, 0xAB41, 0x6900, 0xA9C1, 0xA881, 0x6840,
	0x7800, 0xB8C1, 0xB981, 0x7940, 0xBB01, 0x7BC0, 0x7A80, 0xBA41,
	0xBE01, 0x7EC0, 0x7F80, 0xBF41, 0x7D00, 0xBDC1, 0xBC81, 0x7C40,
	0xB401, 0x74C0, 0x7580, 0xB541, 0x7700, 0xB7C1, 0xB681, 0x7640,
	0x7200, 0xB2C1, 0xB381, 0x7340, 0xB101, 0x71C0, 0x7080, 0xB041,
	0x5000, 0x90C1, 0x9181, 0x5140, 0x9301, 0x53C0, 0x5280, 0x9241,
	0x9601, 0x56C0, 0x5780, 0x9741, 0x5500, 0x95C1, 0x9481, 0x5440,
	0x9C01, 0x5CC0, 0x5D80, 0x9D41, 0x5F00, 0x9FC1, 0x9E81, 0x5E40,
	0x5A00, 0x9AC1, 0x9B81, 0x5B40, 0x9901, 0x59C0, 0x5880, 0x9841,
	0x8801, 0x48C0, 0x4980, 0x8941, 0x4B00, 0x8BC1, 0x8A81, 0x4A40,
	0x4E00, 0x8EC1, 0x8F81, 0x4F40, 0x8D01, 0x4DC0, 0x4C80, 0x8C41,
	0x4400, 0x84C1, 0x8581, 0x4540, 0x8701, 0x47C0, 0x4680, 0x8641,
	0x8201, 0x42C0, 0x4380, 0x8341, 0x4100, 0x81C1, 0x8081, 0x4040
};

static unsigned short const crc16_8005_table[256] = {
	0x0000, 0x8005, 0x800f, 0x000a, 0x801b, 0x001e, 0x0014, 0x8011,
	0x8033, 0x0036, 0x003c, 0x8039, 0x0028, 0x802d, 0x8027, 0x0022,
	0x8063, 0x0066, 0x006c, 0x8069, 0x0078, 0x807d, 0x8077, 0x0072,
	0x0050, 0x8055, 0x805f, 0x005a, 0x804b, 0x004e, 0x0044, 0x8041,
	0x80C3, 0x00C6, 0x00CC, 0x80C9, 0x00D8, 0x80DD, 0x80D7, 0x00D2,
	0x00F0, 0x80F5, 0x80FF, 0x00FA, 0x80EB, 0x00EE, 0x00E4, 0x80E1,
	0x00A0, 0x80A5, 0x80AF, 0x00AA, 0x80BB, 0x00BE, 0x00B4, 0x80B1,
	0x8093, 0x0096, 0x009C, 0x8099, 0x0088, 0x808D, 0x8087, 0x0082,
	0x8183, 0x0186, 0x018C, 0x8189, 0x0198, 0x819D, 0x8197, 0x0192,
	0x01B0, 0x81B5, 0x81BF, 0x01BA, 0x81AB, 0x01AE, 0x01A4, 0x81A1,
	0x01E0, 0x81E5, 0x81EF, 0x01EA, 0x81FB, 0x01FE, 0x01F4, 0x81F1,
	0x81D3, 0x01D6, 0x01DC, 0x81D9, 0x01C8, 0x81CD, 0x81C7, 0x01C2,
	0x0140, 0x8145, 0x814F, 0x014A, 0x815B, 0x015E, 0x0154, 0x8151,
	0x8173, 0x0176, 0x017C, 0x8179, 0x0168, 0x816D, 0x8167, 0x0162,
	0x8123, 0x0126, 0x012C, 0x8129, 0x0138, 0x813D, 0x8137, 0x0132,
	0x0110, 0x8115, 0x811F, 0x011A, 0x810B, 0x010E, 0x0104, 0x8101,
	0x8303, 0x0306, 0x030C, 0x8309, 0x0318, 0x831D, 0x8317, 0x0312,
	0x0330, 0x8335, 0x833F, 0x033A, 0x832B, 0x032E, 0x0324, 0x8321,
	0x0360, 0x8365, 0x836F, 0x036A, 0x837B, 0x037E, 0x0374, 0x8371,
	0x8353, 0x0356, 0x035C, 0x8359, 0x0348, 0x834D, 0x8347, 0x0342,
	0x03C0, 0x83C5, 0x83CF, 0x03CA, 0x83DB, 0x03DE, 0x03D4, 0x83D1,
	0x83F3, 0x03F6, 0x03FC, 0x83F9, 0x03E8, 0x83ED, 0x83E7, 0x03E2,
	0x83A3, 0x03A6, 0x03AC, 0x83A9, 0x03B8, 0x83BD, 0x83B7, 0x03B2,
	0x0390, 0x8395, 0x839F, 0x039A, 0x838B, 0x038E, 0x0384, 0x8381,
	0x0280, 0x8285, 0x828F, 0x028A, 0x829B, 0x029E, 0x0294, 0x8291,
	0x82B3, 0x02B6, 0x02BC, 0x82B9, 0x02A8, 0x82AD, 0x82A7, 0x02A2,
	0x82E3, 0x02E6, 0x02EC, 0x82E9, 0x02F8, 0x82FD, 0x82F7, 0x02F2,
	0x02D0, 0x82D5, 0x82DF, 0x02DA, 0x82CB, 0x02CE, 0x02C4, 0x82C1,
	0x8243, 0x0246, 0x024C, 0x8249, 0x0258, 0x825D, 0x8257, 0x0252,
	0x0270, 0x8275, 0x827F, 0x027A, 0x826B, 0x026E, 0x0264, 0x8261,
	0x0220, 0x8225, 0x822F, 0x022A, 0x823B, 0x023E, 0x0234, 0x8231,
	0x8213, 0x0216, 0x021C, 0x8219, 0x0208, 0x820D, 0x8207, 0x0202
};


static int fd;
uint8_t cam_isp_addr = 0x00;

// 功能：重置CRC校验
void MID_CRC_RESET_CONTROL(unsigned char ResetCRC)
{
	if(ResetCRC)
		CRC_INITIAL_VALUE = 0xffff;
	else
		CRC_INITIAL_VALUE=CRC_INITIAL_VALUE;
}


static unsigned short crc16_byte(unsigned short crc, const unsigned char data) {
	if (g_crc_mode == HC_CRC_MODE_SWCRC) //revert
		return (crc >> 8) ^ crc16_8005_table_revert[(crc ^ data) & 0xffu];
	else
		return ((crc<< 8)&0xff00) ^ crc16_8005_table[((crc>>8) ^ data) & 0xffu];
}

unsigned short MID_Calculate_CRC(unsigned short address, unsigned char value)
{
	int i = 0;
	unsigned char data[3];
	data[0] = (unsigned char)((address >> 8) & 0xffu);
	data[1] = (unsigned char)((address)& 0xffu);
	data[2] = value;

	for (i = 0; i<3; i++) {
		CRC_INITIAL_VALUE = crc16_byte(CRC_INITIAL_VALUE, data[i]);
	}
	return (CRC_INITIAL_VALUE & 0xffff);
}

unsigned short inCRC_calculation(unsigned char* param, unsigned int para_num)
{
    int i = 0;
	MID_CRC_RESET_CONTROL(1);
	for (i = 2; i < para_num; i++)
	{
		MID_Calculate_CRC(0x3000 + i, param[i]);
	}
	return MID_Calculate_CRC(0x80bc, 0x01);
}

int I2CMaster_Read(int dev_addr, unsigned char *value, unsigned char num)
{
    // 检查输入参数是否有效
    if (!value || num == 0) {
        tztek_err("Invalid input parameters\n");
        return RET_FAIL;
    }

    struct i2c_rdwr_ioctl_data i2cdev_data = {0};
    struct i2c_msg msgs[2] = {0};
    unsigned char reg_addr[2] = {0};
    memcpy(reg_addr, value, 2);
    msgs[0].addr = dev_addr;
    msgs[0].flags = 0;
    msgs[0].len = 2;
    msgs[0].buf = reg_addr;

    msgs[1].addr = dev_addr;
    msgs[1].flags = I2C_M_RD;
    msgs[1].len = num;
    msgs[1].buf = value;
    i2cdev_data.nmsgs = 2;
    i2cdev_data.msgs = msgs;
    int ret = ioctl(fd, I2C_RDWR, &i2cdev_data);
    if (ret < 0) {
        tztek_err("I2C write failed: dev_addr=0x%x, ret=%d, errno=%d\n", dev_addr, ret, errno);
        return RET_FAIL;
    }

    return RET_OK;
}

int I2CMaster_Write(int dev_addr, unsigned char *value, unsigned char num)
{
    if (!value || num == 0) {
        tztek_err("Invalid input parameters: dev_addr=0x%x, num=%u\n", dev_addr, num);
        return RET_FAIL;
    }

    struct i2c_rdwr_ioctl_data i2cdev_data = {0};
    struct i2c_msg msg = {0};

    msg.addr = dev_addr;
    msg.flags = 0; // write flag
    msg.len = num;
    msg.buf = value;
    i2cdev_data.nmsgs = 1;
    i2cdev_data.msgs = &msg;
 
    int ret = ioctl(fd, I2C_RDWR, &i2cdev_data);
    if (ret < 0) {
        tztek_err("I2C write failed: dev_addr=0x%x, ret=%d, errno=%d\n", dev_addr, ret, errno);
        return RET_FAIL;
    }
    
    return RET_OK;
}


int BurstWriteRegister(unsigned char SCCBID, unsigned int addr, unsigned char* value, int b16bitAddress, int num)
{
	int ret = RET_OK;
	if (b16bitAddress)
	{
		unsigned char master_data[2+num];
		master_data[0] = (addr >> 8) & 0xff;
		master_data[1] = (addr) & 0xff;
		memcpy(master_data+2, value, num);
		ret = I2CMaster_Write(SCCBID >> 1, master_data, 2+num);
        if(ret < 0) {
            tztek_err("BurstWriteRegister error\n");
            return ret;
        }
	}
	return ret;
}

int ReadRegister(int SCCBID, int addr, int *dat, int b16bitAddress)
{
	unsigned char slaveAddr = (SCCBID >> 1) & 0xff;
	unsigned char slave_data[2] = {static_cast<unsigned char>((addr >> 8) & 0xff), 
                              static_cast<unsigned char>((addr) & 0xff)};

	int ret = RET_OK;
	if (b16bitAddress)
	{
		ret = I2CMaster_Read(slaveAddr, slave_data, 1);
        if(ret < 0) {
            tztek_err("ReadRegister error\n");
            return ret;
        }
		*dat = slave_data[0] & 0xff;
	}

	return ret;
}

int WriteRegister(int SCCBID , int addr, int dat, int b16bitAddress)
{
	int ret = RET_OK;
	unsigned char slaveAddr = (SCCBID >> 1) & 0xff;
	if (b16bitAddress)
	{
		unsigned char master_data[3] = {static_cast<unsigned char>((addr >> 8) & 0xff), 
                               static_cast<unsigned char>((addr) & 0xff), 
                               static_cast<unsigned char>(dat & 0xff)};
		ret = I2CMaster_Write(slaveAddr, master_data, sizeof(master_data));
        if(ret < 0) {
            tztek_err("WriteRegister error\n");
            return ret;
        }
	}

	return ret;
}

static int crcInit()
{
	//[0]: CRC clear, [1]: poly 8005, [2]:	init vaule 0xFFFF
	int ret1 = WriteRegister(cam_isp_addr, 0x966a, 0x07, 1);
	int ret2 = WriteRegister(cam_isp_addr, 0x966a, 0x06, 1);
	return ret1 & ret1;
}

int BurstReadRegister(unsigned char SCCBID, unsigned int addr, unsigned char* value, int b16bitAddress, unsigned char num)
{
    unsigned char slaveAddr = (SCCBID >> 1) & 0xff;
	int ret = RET_OK;
    if (b16bitAddress)
    {
        unsigned char master_data[2] = {static_cast<unsigned char>((addr >> 8) & 0xff), 
                              static_cast<unsigned char>((addr) & 0xff)};
        value[0] = master_data[0];
        value[1] = master_data[1];
        ret = I2CMaster_Read(slaveAddr, value, num);
    }
    return ret;
}

int HostCmd_Set(int i2c_dev, unsigned char* param, unsigned int para_num, unsigned int timeout)
{
	unsigned short crc = inCRC_calculation(param, para_num);
    int i = 0;
	int ret = RET_OK;
	*param = (crc >> 8) & 0xff;
	*(param+1) = crc & 0xff;
	for (i = 0; i < para_num; i += BURST_SIZE)
	{
		if(para_num - i > BURST_SIZE) {
			ret =  BurstWriteRegister(cam_isp_addr, 0x3000 + i, param + i, 1, BURST_SIZE);
			if (ret == RET_FAIL)
			{
				return ret;
			}
		}else {
			ret =  BurstWriteRegister(cam_isp_addr, 0x3000 + i, param + i, 1, para_num - i);
			if (ret == RET_FAIL)
			{
				return ret;
			}
		}
	}

	ret = WriteRegister(cam_isp_addr, 0x80BC, 0x01, 1);
	if (ret == RET_FAIL)
		return ret;
	int status = 0;
	int timer = 0;
	// waiting for the task to be done
	while(status != E_HC_STATUS_DONE)
	{
		ret = ReadRegister(cam_isp_addr, HC_STATUS_REG, &status, 1);
		if (ret == RET_FAIL)
			return ret;
		_CHECK_CMD_CRC;
		_CHECK_CMD_ERR;
		usleep(10 * 1000);  // delay 1ms
		timer += 1;
		if (timer > timeout)
		{
			return RET_FAIL;
		}
	}

	return ret;
}
int HostCmd_Set_Mul(int i2c_dev, unsigned char* param, unsigned int para_num, unsigned int timeout)
{
    int ret =  RET_OK;
    int retry = 0;

    for (retry = 0; retry < RETRY_COUNT; retry++)
    {
        /* code */
        ret = HostCmd_Set(i2c_dev, param, para_num, timeout);
        if(ret){
            break;
        }
        usleep(1 * 1000);
    }
    if(ret < 0)
    {
        tztek_err(">>>> status error!!!!!\n");
    }
    return ret;
}
int SendCmd_PageRead(int i2c_dev, unsigned char* buf, unsigned short pgIdx)
{
	unsigned int para_num = 8;
	unsigned char para[8];
	para[0] = 0xff;		//crc
	para[1] = 0xff;
	para[2] = 0;//g_hc_seqIdx++;	 // hc_seq_num
	para[3] = CMD_SERIAL_FLASH_READ; //stream ctrl
	para[4] = 0x00;			//para num hi
	para[5] = 0x02;			//para num lo
	para[6] = (pgIdx >> 8) & 0xff;
	para[7] = (pgIdx >> 0) & 0xff;
	
	if (HostCmd_Set_Mul(i2c_dev, para, para_num, 100) == -1)
	{
		printf("SendCmd_PageRead will return -1\n");
		return -1;
	}

	unsigned char out_buf[7];
	BurstReadRegister(cam_isp_addr, HC_OUT_BUF_REG, out_buf, 1, 7);
	for (int i = 0; i < SF_PAGE_SIZE; i += BURST_SIZE)
	{
		BurstReadRegister(cam_isp_addr, HC_OUT_DAT_REG + i, buf + i, 1, BURST_SIZE);
	}

	return 1;
}

int Down_Calibration(int i2c_dev, struct CalibrationData *calibration_data)
{
    int len = SF_PAGE_SIZE;
    unsigned char r_buf[SF_PAGE_SIZE];
    unsigned char *d_src = NULL;
	int ret = RET_OK;
		
    d_src = calibration_data->buf;
    /* init */
	for(int i = 0; i < CAL_LEN_PAGE; i++)
	{
		usleep(1 * 1000);
		memset(r_buf, '\0', PAGE_SIZE);
		ret = SendCmd_PageRead(i2c_dev, r_buf, CALIBRATION_START_PAGE + i);
		if(ret == RET_FAIL)
            return ret;
		memcpy(d_src, r_buf, len);
		d_src += len;
	}
	tztek_info("len of calibration_data->buf = %ld\n", strlen((const char *)calibration_data->buf));

    return RET_OK;
}

int read_serial_num(int i2c_dev, unsigned char *src, int len, int page_offset)
{
    if (!src || len <= 0) {
        tztek_err("Invalid input parameters\n");
        return RET_FAIL;
    }
	int ret =  RET_OK;
    unsigned char r_buf[SF_PAGE_SIZE] = {0};
    if(len > PAGE_SIZE)
    {
    	tztek_err(">>>> read serial number too long.\n");
    	return RET_FAIL;
    }

    ret = SendCmd_PageRead(i2c_dev, r_buf, LEOSER_START_PAGE + page_offset);
    //printf(">>>>> Start read leopard serial number: %s\n", r_buf);
    if(ret){
		int copy_len = len > SF_PAGE_SIZE ? SF_PAGE_SIZE : len;
        memcpy(src, r_buf, copy_len);
    }

    return ret;
}

int open_device(int i2c_dev)
{
	char dev_name[12] = {0};
	sprintf(dev_name, "/dev/i2c-%d", i2c_dev);

	fd = open(dev_name,O_RDWR);
	if(-1 == fd) {
		tztek_err("open /dev/i2c-0 error\n");
		return -1;
	}
	return fd;
}

int leopard_get_sensor_parameter(uint8_t isp_addr, sensor_intrinsic_parameter_t *sip)
{
	int ret = RET_OK;
	int i2c_dev = 0;
	i2c_dev = open_device(0);
	cam_isp_addr = isp_addr;
	// 用于存储读取的参数数据
	vector<string> param_data; 
	struct CalibrationData calibration_data;

    /* malloc */
    calibration_data.len = SF_PAGE_SIZE * CAL_LEN_PAGE;
    calibration_data.buf = (unsigned char *)malloc(calibration_data.len + PAGE_SIZE);
    if (calibration_data.buf == NULL) {
      tztek_err(" malloc failed\n");
      return RET_FAIL;
    }
	memset(sip, 0, sizeof(sensor_intrinsic_parameter_t));
    tztek_info("calibration_data.len:%d\t%d\n", calibration_data.len, PAGE_SIZE);
    memset(calibration_data.buf, '\0', calibration_data.len + PAGE_SIZE);
	ret = Down_Calibration(i2c_dev, &calibration_data);
    if (RET_OK == ret) {
		// 将unsigned char*转换为string（确保正确处理二进制数据中的'\0'）
		string data(reinterpret_cast<char*>(calibration_data.buf), calibration_data.len);
		istringstream iss(data);
		string line;
		
		// 逐行读取并处理（最多60行）
		while (std::getline(iss, line) && param_data.size() < 60) {
			// 截断过长的行（最多59个字符）
			if (line.length() > 59) {
				line.resize(59);
			}
			param_data.push_back(line);
		}
		
		// 释放原始缓冲区
		if (calibration_data.buf) {
			free(calibration_data.buf);
			calibration_data.buf = nullptr;
			calibration_data.len = 0;
		}
	}

	// 查找并解析参数到结构体
    for (const auto& line : param_data) {
        if (line.find("  k1:") != string::npos) {
            sscanf(line.c_str(), "  k1: %lf", &sip->k1);
        } else if (line.find("  k2:") != string::npos) {
            sscanf(line.c_str(), "  k2: %lf", &sip->k2);
        } else if (line.find("  k3:") != string::npos) {
            sscanf(line.c_str(), "  k3: %lf", &sip->k3);
        } else if (line.find("  k4:") != string::npos) {
            sscanf(line.c_str(), "  k4: %lf", &sip->k4);
        } else if (line.find("  k5:") != string::npos) {
            sscanf(line.c_str(), "  k5: %lf", &sip->k5);
        } else if (line.find("  k6:") != string::npos) {
            sscanf(line.c_str(), "  k6: %lf", &sip->k6);
        } else if (line.find("  p1:") != string::npos) {
            sscanf(line.c_str(), "  p1: %lf", &sip->p1);
        } else if (line.find("  p2:") != string::npos) {
            sscanf(line.c_str(), "  p2: %lf", &sip->p2);
        } else if (line.find("cx:") != string::npos) {
            sscanf(line.c_str(), "cx: %lf", &sip->center_u);
        } else if (line.find("cy:") != string::npos) {
            sscanf(line.c_str(), "cy: %lf", &sip->center_v);
        } else if (line.find("fx:") != string::npos) {
            sscanf(line.c_str(), "fx: %lf", &sip->focal_u);
        } else if (line.find("fy:") != string::npos) {
            sscanf(line.c_str(), "fy: %lf", &sip->focal_v);
        } else if (line.find("serial_number:") != string::npos) {
            size_t pos = line.find(':');
            if (pos != std::string::npos) {
                string serialStr = line.substr(pos + 1);
                // 去除前后空格
                size_t first = serialStr.find_first_not_of(" \t");
                size_t last = serialStr.find_last_not_of(" \t");
                if (first != string::npos && last != string::npos) {
                    serialStr = serialStr.substr(first, last - first + 1);
                    // 复制到结构体中，最多39个字符（留一个位置给NULL终止符）
                    size_t len = min(serialStr.length(), sizeof(sip->serial_num) - 1);
                    memcpy(sip->serial_num, serialStr.c_str(), len);
                    sip->serial_num[len] = '\0'; // 确保以NULL结尾
                }
            }
        }
    }

	return 0; 
}
