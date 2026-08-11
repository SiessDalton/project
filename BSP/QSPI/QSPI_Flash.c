#include "QSPI_Flash.h"

QSPI_HandleTypeDef hqspi;	// QSPI���

/*************************************************************************************************
*	�� �� ��: HAL_QSPI_MspInit
*	��ڲ���: hqspi - QSPI_HandleTypeDef����ı���������ʾ�����QSPI���
*	�� �� ֵ: ��
*	��������: QSPI���ų�ʼ������
*	˵    ��: �ú����ᱻ	MX_QUADSPI_Init ��������	
*************************************************************************************************/

void HAL_QSPI_MspInit(QSPI_HandleTypeDef* hqspi)
{
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	if(hqspi->Instance==QUADSPI)
	{
		__HAL_RCC_QSPI_CLK_ENABLE();	// ʹ��QSPIʱ��

		__HAL_RCC_QSPI_FORCE_RESET();
		__HAL_RCC_QSPI_RELEASE_RESET();		
		
		GPIO_QUADSPI_CLK_ENABLE;		// ʹ�� QUADSPI_CLK IO��ʱ��
		GPIO_QUADSPI_BK1_NCS_ENABLE;	// ʹ�� QUADSPI_BK1_NCS IO��ʱ��
		GPIO_QUADSPI_BK1_IO0_ENABLE;	// ʹ�� QUADSPI_BK1_IO0 IO��ʱ��
		GPIO_QUADSPI_BK1_IO1_ENABLE;	// ʹ�� QUADSPI_BK1_IO1 IO��ʱ��
		GPIO_QUADSPI_BK1_IO2_ENABLE;	// ʹ�� QUADSPI_BK1_IO2 IO��ʱ��
		GPIO_QUADSPI_BK1_IO3_ENABLE;	// ʹ�� QUADSPI_BK1_IO3 IO��ʱ��
		
		/******************************************************  
		PB2     ------> QUADSPI_CLK	
		PB6     ------> QUADSPI_BK1_NCS 		
		PD11    ------> QUADSPI_BK1_IO0
		PD12    ------> QUADSPI_BK1_IO1		
		PE2     ------> QUADSPI_BK1_IO2	
		PD13    ------> QUADSPI_BK1_IO3
		*******************************************************/
		
		GPIO_InitStruct.Mode 		= GPIO_MODE_AF_PP;
		GPIO_InitStruct.Pull 		= GPIO_NOPULL;
		GPIO_InitStruct.Speed 		= GPIO_SPEED_FREQ_VERY_HIGH;
		
		GPIO_InitStruct.Pin 			= QUADSPI_CLK_PIN;
		GPIO_InitStruct.Alternate 	= QUADSPI_CLK_AF;
		HAL_GPIO_Init(QUADSPI_CLK_PORT, &GPIO_InitStruct);

		GPIO_InitStruct.Pin 			= QUADSPI_BK1_NCS_PIN;
		GPIO_InitStruct.Alternate 	= QUADSPI_BK1_NCS_AF;
		HAL_GPIO_Init(QUADSPI_BK1_NCS_PORT, &GPIO_InitStruct);
		
		GPIO_InitStruct.Pin 			= QUADSPI_BK1_IO0_PIN;
		GPIO_InitStruct.Alternate 	= QUADSPI_BK1_IO0_AF;
		HAL_GPIO_Init(QUADSPI_BK1_IO0_PORT, &GPIO_InitStruct);
		
		GPIO_InitStruct.Pin 			= QUADSPI_BK1_IO1_PIN;
		GPIO_InitStruct.Alternate 	= QUADSPI_BK1_IO1_AF;
		HAL_GPIO_Init(QUADSPI_BK1_IO1_PORT, &GPIO_InitStruct);
		
		GPIO_InitStruct.Pin 			= QUADSPI_BK1_IO2_PIN;
		GPIO_InitStruct.Alternate 	= QUADSPI_BK1_IO2_AF;
		HAL_GPIO_Init(QUADSPI_BK1_IO2_PORT, &GPIO_InitStruct);		
		
		GPIO_InitStruct.Pin 			= QUADSPI_BK1_IO3_PIN;
		GPIO_InitStruct.Alternate 	= QUADSPI_BK1_IO3_AF;
		HAL_GPIO_Init(QUADSPI_BK1_IO3_PORT, &GPIO_InitStruct);
	}
}

/*************************************************************************************************
*	�� �� ��: MX_QUADSPI_Init
*	��ڲ���: ��
*	�� �� ֵ: ��
*	��������: ��ʼ�� QSPI ����
*	˵    ��: ��	
**************************************************************************************************/

void MX_QUADSPI_Init(void)
{
	uint32_t i;
   char *p;
	
    /* ������ֶ����㣬��ֹ��Ϊȫ�ֱ�����ʱ��û�����㣬�˴��ο������������� */
    p = (char *)&hqspi;
    for (i = 0; i < sizeof(hqspi); i++)
    {
        *p++ = 0;
    }	
	 
	hqspi.Instance  = QUADSPI;   
	HAL_QSPI_DeInit(&hqspi) ;		// ��λQSPI

	hqspi.Instance 					= QUADSPI;									// QSPI����

	hqspi.Init.ClockPrescaler 		= 3;											// QSPI clock = AHB3/(3+1) = 60MHz (80MHz不稳定,60MHz为上限)
	hqspi.Init.FifoThreshold 		= 32;											// FIFO��ֵ
	hqspi.Init.SampleShifting		= QSPI_SAMPLE_SHIFTING_NONE;			// no sample shift
	hqspi.Init.FlashSize 			= 23;											// flash��С��FLASH �е��ֽ��� = 2^[FSIZE+1]�����İ������8M�ֽڵ�W25Q64����������Ϊ22
	hqspi.Init.ChipSelectHighTime = QSPI_CS_HIGH_TIME_1_CYCLE;			// Ƭѡ���ָߵ�ƽ��ʱ��
	hqspi.Init.ClockMode 			= QSPI_CLOCK_MODE_3;						// ģʽ3
	hqspi.Init.FlashID 				= QSPI_FLASH_ID_1;						// ʹ��QSPI1
	hqspi.Init.DualFlash 			= QSPI_DUALFLASH_DISABLE;				// ��ֹ˫����ģʽ

	HAL_QSPI_Init(&hqspi); // ��ʼ������
}
 
/*************************************************************************************************
*	�� �� ��: QSPI_Flash_Init
*	��ڲ���: ��
*	�� �� ֵ: QSPI_Flash_OK - ��ʼ���ɹ���W25Qxx_ERROR_INIT - ��ʼ������
*	��������: ��ʼ�� QSPI ���ã���ȡW25Q64ID
*	˵    ��: ��	
*************************************************************************************************/

uint8_t QSPI_Flash_Init(void)
{

	MX_QUADSPI_Init();				// ��ʼ�� QSPI ����

	return QSPI_Flash_OK;			// ���سɹ���־	
}

/*************************************************************************************************
*	�� �� ��: QSPI_Flash_AutoPollingMemReady
*	��ڲ���: ��
*	�� �� ֵ: QSPI_Flash_OK - ͨ������������W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*	��������: ʹ���Զ���ѯ��־��ѯ���ȴ�ͨ�Ž���
*	˵    ��: ÿһ��ͨ�Ŷ�Ӧ�õ��ôκ������ȴ�ͨ�Ž������������Ĳ���	
**************************************************************************************************/

uint8_t QSPI_Flash_AutoPollingMemReady(void)
{
	QSPI_CommandTypeDef     s_command;	   // QSPI��������
	QSPI_AutoPollingTypeDef s_config;		// ��ѯ�Ƚ�������ò���

	s_command.InstructionMode   = QSPI_INSTRUCTION_1_LINE;			// 1��ָ��ģʽ
	s_command.AddressMode       = QSPI_ADDRESS_NONE;					// �޵�ַģʽ
	s_command.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;			//	�޽����ֽ� 
	s_command.DdrMode           = QSPI_DDR_MODE_DISABLE;	     	 	// ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY;	   	// DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;	   	//	ÿ�δ������ݶ�����ָ��	
	s_command.DataMode          = QSPI_DATA_1_LINE;						// 1������ģʽ
	s_command.DummyCycles       = 0;											//	�����ڸ���
	s_command.Instruction       = QSPI_FLASH_ReadStatus_REG1;	   // ��״̬��Ϣ�Ĵ���
																					
// ��ͣ�Ĳ�ѯ QSPI_FLASH_ReadStatus_REG1 �Ĵ���������ȡ����״̬�ֽ��е� QSPI_FLASH_REG1_BUSY ��ͣ����0���Ƚ�
// ��״̬�Ĵ���1�ĵ�0λ��ֻ������Busy��־λ�������ڲ���/д������/д����ʱ�ᱻ��1�����л�ͨ�Ž���Ϊ0
	
	s_config.Match           = 0;   									//	ƥ��ֵ
	s_config.MatchMode       = QSPI_MATCH_MODE_AND;	      	//	������
	s_config.Interval        = 0x10;	                     	//	��ѯ���
	s_config.AutomaticStop   = QSPI_AUTOMATIC_STOP_ENABLE;	// �Զ�ֹͣģʽ
	s_config.StatusBytesSize = 1;	                        	//	״̬�ֽ���
	s_config.Mask            = QSPI_FLASH_REG1_BUSY;	   // ������ѯģʽ�½��յ�״̬�ֽڽ������Σ�ֻ�Ƚ���Ҫ�õ���λ
		
	// ������ѯ�ȴ�����
	if (HAL_QSPI_AutoPolling(&hqspi, &s_command, &s_config, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING; // ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK; // ͨ����������

}

/*************************************************************************************************
*	�� �� ��: QSPI_Flash_Reset
*	��ڲ���: ��
*	�� �� ֵ: QSPI_Flash_OK - ��λ�ɹ���W25Qxx_ERROR_INIT - ��ʼ������
*	��������: ��λ����
*	˵    ��: ��	
*************************************************************************************************/

uint8_t QSPI_Flash_Reset(void)	
{
	QSPI_CommandTypeDef s_command;	// QSPI��������

	s_command.InstructionMode   = QSPI_INSTRUCTION_1_LINE;   	// 1��ָ��ģʽ
	s_command.AddressMode 		 = QSPI_ADDRESS_NONE;   			// �޵�ַģʽ
	s_command.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE; 	// �޽����ֽ� 
	s_command.DdrMode           = QSPI_DDR_MODE_DISABLE;     	// ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY; 	// DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;	 	// ÿ�δ������ݶ�����ָ��
	s_command.DataMode 			 = QSPI_DATA_NONE;       			// ������ģʽ	
	s_command.DummyCycles 		 = 0;                     			// �����ڸ���
	s_command.Instruction 		 = QSPI_FLASH_EnableReset;       // ִ�и�λʹ������

	// ���͸�λʹ������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) 
	{
		return W25Qxx_ERROR_INIT;			// �������ʧ�ܣ����ش�����Ϣ
	}
	// ʹ���Զ���ѯ��־λ���ȴ�ͨ�Ž���
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING;	// ��ѯ�ȴ�����Ӧ
	}

	s_command.Instruction  = QSPI_FLASH_ResetDevice;     // ��λ��������    

	//���͸�λ��������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) 
	{
		return W25Qxx_ERROR_INIT;		  // �������ʧ�ܣ����ش�����Ϣ
	}
	// ʹ���Զ���ѯ��־λ���ȴ�ͨ�Ž���
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING;	// ��ѯ�ȴ�����Ӧ
	}	
	return QSPI_Flash_OK;	// ��λ�ɹ�
}

/*************************************************************************************************
*	�� �� ��: QSPI_Flash_ReadID
*	��ڲ���: ��
*	�� �� ֵ: W25Qxx_ID - ��ȡ��������ID��W25Qxx_ERROR_INIT - ͨ�š���ʼ������
*	��������: ��ʼ�� QSPI ���ã���ȡ����ID
*	˵    ��: ��	
**************************************************************************************************/

uint32_t QSPI_Flash_ReadID(void)	
{
	QSPI_CommandTypeDef s_command;	// QSPI��������
	uint8_t	QSPI_ReceiveBuff[3];		// �洢QSPI����������
	uint32_t	W25Qxx_ID;					// ������ID

	s_command.InstructionMode   = QSPI_INSTRUCTION_1_LINE;    // 1��ָ��ģʽ
	s_command.AddressSize       = QSPI_ADDRESS_24_BITS;     	 // 24λ��ַ
	s_command.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;  // �޽����ֽ� 
	s_command.DdrMode           = QSPI_DDR_MODE_DISABLE;      // ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY;  // DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;	 // ÿ�δ������ݶ�����ָ��
	s_command.AddressMode		 = QSPI_ADDRESS_NONE;   		 // �޵�ַģʽ
	s_command.DataMode			 = QSPI_DATA_1_LINE;       	 // 1������ģʽ
	s_command.DummyCycles 		 = 0;                   		 // �����ڸ���
	s_command.NbData 				 = 3;                          // �������ݵĳ���
	s_command.Instruction 		 = QSPI_FLASH_JedecID;         // ִ�ж�����ID����

	// ����ָ��
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) 
	{
//		return W25Qxx_ERROR_INIT;		// �������ʧ�ܣ����ش�����Ϣ
	}
	// ��������
	if (HAL_QSPI_Receive(&hqspi, QSPI_ReceiveBuff, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) 
	{
//		return W25Qxx_ERROR_TRANSMIT;  // �������ʧ�ܣ����ش�����Ϣ
	}
	// ���õ���������ϳ�ID
	W25Qxx_ID = (QSPI_ReceiveBuff[0] << 16) | (QSPI_ReceiveBuff[1] << 8 ) | QSPI_ReceiveBuff[2];

	return W25Qxx_ID; // ����ID
}



/*************************************************************************************************
*	�� �� ��: QSPI_Flash_MemoryMappedMode
*	��ڲ���: ��
*	�� �� ֵ: QSPI_Flash_OK - дʹ�ܳɹ���W25Qxx_ERROR_WriteEnable - дʹ��ʧ��
*	��������: ��QSPI����Ϊ�ڴ�ӳ��ģʽ
*	˵    ��: ����Ϊ�ڴ�ӳ��ģʽʱ��ֻ�ܶ�������д������	
**************************************************************************************************/

uint8_t QSPI_Flash_MemoryMappedMode(void)
{
	QSPI_CommandTypeDef      s_command;				 // QSPI��������
	QSPI_MemoryMappedTypeDef s_mem_mapped_cfg;	 // �ڴ�ӳ����ʲ���

	s_command.InstructionMode   = QSPI_INSTRUCTION_1_LINE;    		// 1��ָ��ģʽ
	s_command.AddressSize       = QSPI_ADDRESS_24_BITS;            // 24λ��ַ
	s_command.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;  		// �޽����ֽ� 
	s_command.DdrMode           = QSPI_DDR_MODE_DISABLE;     		// ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY; 		// DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;			// ÿ�δ������ݶ�����ָ��	
	s_command.AddressMode 		 = QSPI_ADDRESS_4_LINES; 				// 4�ߵ�ַģʽ
	s_command.DataMode    		 = QSPI_DATA_4_LINES;    				// 4������ģʽ
	s_command.DummyCycles 		 = 6;                    				// �����ڸ���
	s_command.Instruction 		 = QSPI_FLASH_FastReadQuad_IO; 		// 1-4-4ģʽ��(1��ָ��4�ߵ�ַ4������)�����ٶ�ȡָ��
	
	s_mem_mapped_cfg.TimeOutActivation = QSPI_TIMEOUT_COUNTER_DISABLE; // ���ó�ʱ������, nCS ���ּ���״̬
	s_mem_mapped_cfg.TimeOutPeriod     = 0;									 // ��ʱ�ж�����

	QSPI_Flash_Reset();		// ��λW25Qxx
	
	if (HAL_QSPI_MemoryMapped(&hqspi, &s_command, &s_mem_mapped_cfg) != HAL_OK)	// ��������
	{
		return W25Qxx_ERROR_MemoryMapped; 	// �����ڴ�ӳ��ģʽ����
	}

	/* 开启D-Cache后, 需要清除QSPI区域的缓存, 确保读取到Flash中的最新数据 */
	if (SCB->CCR & SCB_CCR_DC_Msk)
	{
		SCB_InvalidateDCache_by_Addr((uint32_t*)QSPI_Mem_Addr, 0x100000);  /* 无效化前1MB缓存 */
	}

	return QSPI_Flash_OK; // ���óɹ�
}

/*************************************************************************************************
*	�� �� ��: QSPI_Flash_WriteEnable
*	��ڲ���: ��
*	�� �� ֵ: QSPI_Flash_OK - дʹ�ܳɹ���W25Qxx_ERROR_WriteEnable - дʹ��ʧ��
*	��������: ����дʹ������
*	˵    ��: ��	
**************************************************************************************************/

uint8_t QSPI_Flash_WriteEnable(void)
{
	QSPI_CommandTypeDef     s_command;	   // QSPI��������
	QSPI_AutoPollingTypeDef s_config;		// ��ѯ�Ƚ�������ò���

	s_command.InstructionMode   	= QSPI_INSTRUCTION_1_LINE;    	// 1��ָ��ģʽ
	s_command.AddressMode 			= QSPI_ADDRESS_NONE;   		      // �޵�ַģʽ
	s_command.AlternateByteMode 	= QSPI_ALTERNATE_BYTES_NONE;  	// �޽����ֽ� 
	s_command.DdrMode           	= QSPI_DDR_MODE_DISABLE;      	// ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  	= QSPI_DDR_HHC_ANALOG_DELAY;  	// DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          	= QSPI_SIOO_INST_EVERY_CMD;		// ÿ�δ������ݶ�����ָ��	
	s_command.DataMode 				= QSPI_DATA_NONE;       	      // ������ģʽ
	s_command.DummyCycles 			= 0;                   	         // �����ڸ���
	s_command.Instruction	 		= QSPI_FLASH_WriteEnable;      	// ����дʹ������

	// ����дʹ������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) 
	{
		return W25Qxx_ERROR_WriteEnable;	//
	}
	
// ��ͣ�Ĳ�ѯ QSPI_FLASH_ReadStatus_REG1 �Ĵ���������ȡ����״̬�ֽ��е� QSPI_FLASH_REG1_WEL ��ͣ���� 0x02 ���Ƚ�
// ��״̬�Ĵ���1�ĵ�1λ��ֻ������WELдʹ�ܱ�־λ���ñ�־λΪ1ʱ���������Խ���д����
	
	s_config.Match           = 0x02;  								// ƥ��ֵ
	s_config.Mask            = QSPI_FLASH_REG1_WEL;	 		// ��״̬�Ĵ���1�ĵ�1λ��ֻ������WELдʹ�ܱ�־λ���ñ�־λΪ1ʱ���������Խ���д����
	s_config.MatchMode       = QSPI_MATCH_MODE_AND;			 	// ������
	s_config.StatusBytesSize = 1;									 	// ״̬�ֽ���
	s_config.Interval        = 0x10;							 		// ��ѯ���
	s_config.AutomaticStop   = QSPI_AUTOMATIC_STOP_ENABLE;	// �Զ�ֹͣģʽ

	s_command.Instruction    = QSPI_FLASH_ReadStatus_REG1;	// ��״̬��Ϣ�Ĵ���
	s_command.DataMode       = QSPI_DATA_1_LINE;					// 1������ģʽ
	s_command.NbData         = 1;										// ���ݳ���

	// ������ѯ�ȴ�����	
	if (HAL_QSPI_AutoPolling(&hqspi, &s_command, &s_config, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING; 	// ��ѯ�ȴ�����Ӧ
	}	
	return QSPI_Flash_OK;  // ͨ����������
}

/*************************************************************************************************
*
*	�� �� ��: QSPI_Flash_SectorErase
*
*	��ڲ���: SectorAddress - Ҫ�����ĵ�ַ
*
*	�� �� ֵ: QSPI_Flash_OK - �����ɹ�
*			    W25Qxx_ERROR_Erase - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: ������������������ÿ�β���4K�ֽ�
*
*	˵    ��: 1.���� W25Q64JV �����ֲ�����Ĳ����ο�ʱ�䣬����ֵΪ 45ms�����ֵΪ400ms
*				 2.ʵ�ʵĲ����ٶȿ��ܴ���45ms��Ҳ����С��45ms
*				 3.flashʹ�õ�ʱ��Խ������������ʱ��Ҳ��Խ��
*
**************************************************************************************************/

uint8_t QSPI_Flash_SectorErase(uint32_t SectorAddress)	
{
	QSPI_CommandTypeDef s_command;	// QSPI��������
	
	s_command.InstructionMode   	= QSPI_INSTRUCTION_1_LINE;    // 1��ָ��ģʽ
	s_command.AddressSize       	= QSPI_ADDRESS_24_BITS;       // 24λ��ַģʽ
	s_command.AlternateByteMode 	= QSPI_ALTERNATE_BYTES_NONE;  //	�޽����ֽ� 
	s_command.DdrMode           	= QSPI_DDR_MODE_DISABLE;      // ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  	= QSPI_DDR_HHC_ANALOG_DELAY;  // DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          	= QSPI_SIOO_INST_EVERY_CMD;	// ÿ�δ������ݶ�����ָ��
	s_command.AddressMode 			= QSPI_ADDRESS_1_LINE;        // 1�ߵ�ַģʽ
	s_command.DataMode 				= QSPI_DATA_NONE;             // ������
	s_command.DummyCycles 			= 0;                          // �����ڸ���
	s_command.Address           	= SectorAddress;              // Ҫ�����ĵ�ַ
	s_command.Instruction	 		= QSPI_FLASH_SectorErase;     // ������������

	// ����дʹ��
	if (QSPI_Flash_WriteEnable() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_WriteEnable;		// дʹ��ʧ��
	}
	// ������������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_Erase;				// ����ʧ��
	}
	// ʹ���Զ���ѯ��־λ���ȴ������Ľ��� 
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING;		// ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK; // �����ɹ�
}

/*************************************************************************************************
*
*	�� �� ��: QSPI_Flash_BlockErase_32K
*
*	��ڲ���: SectorAddress - Ҫ�����ĵ�ַ
*
*	�� �� ֵ: QSPI_Flash_OK - �����ɹ�
*			    W25Qxx_ERROR_Erase - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: ���п����������ÿ�β���32K�ֽ�
*
*	˵    ��: 1.���� W25Q64JV �����ֲ�����Ĳ����ο�ʱ�䣬����ֵΪ 120ms�����ֵΪ1600ms
*				 2.ʵ�ʵĲ����ٶȿ��ܴ���120ms��Ҳ����С��120ms
*				 3.flashʹ�õ�ʱ��Խ������������ʱ��Ҳ��Խ��
*
*************************************************************************************************/

uint8_t QSPI_Flash_BlockErase_32K (uint32_t SectorAddress)	
{
	QSPI_CommandTypeDef s_command;	// QSPI��������
	
	s_command.InstructionMode   	= QSPI_INSTRUCTION_1_LINE;    // 1��ָ��ģʽ
	s_command.AddressSize       	= QSPI_ADDRESS_24_BITS;       // 24λ��ַģʽ
	s_command.AlternateByteMode 	= QSPI_ALTERNATE_BYTES_NONE;  //	�޽����ֽ� 
	s_command.DdrMode           	= QSPI_DDR_MODE_DISABLE;      // ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  	= QSPI_DDR_HHC_ANALOG_DELAY;  // DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          	= QSPI_SIOO_INST_EVERY_CMD;	// ÿ�δ������ݶ�����ָ��
	s_command.AddressMode 			= QSPI_ADDRESS_1_LINE;        // 1�ߵ�ַģʽ
	s_command.DataMode 				= QSPI_DATA_NONE;             // ������
	s_command.DummyCycles 			= 0;                          // �����ڸ���
	s_command.Address           	= SectorAddress;              // Ҫ�����ĵ�ַ
	s_command.Instruction	 		= QSPI_FLASH_BlockErase_32K;  // ��������ÿ�β���32K�ֽ�

	// ����дʹ��	
	if (QSPI_Flash_WriteEnable() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_WriteEnable;		// дʹ��ʧ��
	}
	// ������������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_Erase;				// ����ʧ��
	}
	// ʹ���Զ���ѯ��־λ���ȴ������Ľ��� 
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING;		// ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK;	// �����ɹ�
}

/*************************************************************************************************
*
*	�� �� ��: QSPI_Flash_BlockErase_64K
*
*	��ڲ���: SectorAddress - Ҫ�����ĵ�ַ
*
*	�� �� ֵ: QSPI_Flash_OK - �����ɹ�
*			    W25Qxx_ERROR_Erase - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: ���п����������ÿ�β���64K�ֽ�
*
*	˵    ��: 1.���� W25Q64JV �����ֲ�����Ĳ����ο�ʱ�䣬����ֵΪ 150ms�����ֵΪ2000ms
*				 2.ʵ�ʵĲ����ٶȿ��ܴ���150ms��Ҳ����С��150ms
*				 3.flashʹ�õ�ʱ��Խ������������ʱ��Ҳ��Խ��
*				 4.ʵ��ʹ�ý���ʹ��64K������������ʱ�����
*
**************************************************************************************************/

uint8_t QSPI_Flash_BlockErase_64K (uint32_t SectorAddress)	
{
	QSPI_CommandTypeDef s_command;	// QSPI��������
	
	s_command.InstructionMode   	= QSPI_INSTRUCTION_1_LINE;    // 1��ָ��ģʽ
	s_command.AddressSize       	= QSPI_ADDRESS_24_BITS;       // 24λ��ַģʽ
	s_command.AlternateByteMode 	= QSPI_ALTERNATE_BYTES_NONE;  //	�޽����ֽ� 
	s_command.DdrMode           	= QSPI_DDR_MODE_DISABLE;      // ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  	= QSPI_DDR_HHC_ANALOG_DELAY;  // DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          	= QSPI_SIOO_INST_EVERY_CMD;	// ÿ�δ������ݶ�����ָ��
	s_command.AddressMode 			= QSPI_ADDRESS_1_LINE;        // 1�ߵ�ַģʽ
	s_command.DataMode 				= QSPI_DATA_NONE;             // ������
	s_command.DummyCycles 			= 0;                          // �����ڸ���
	s_command.Address           	= SectorAddress;              // Ҫ�����ĵ�ַ
	s_command.Instruction	 		= QSPI_FLASH_BlockErase_64K;  // ��������ÿ�β���64K�ֽ�	

	// ����дʹ��
	if (QSPI_Flash_WriteEnable() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_WriteEnable;	// дʹ��ʧ��
	}
	// ������������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_Erase;			// ����ʧ��
	}
	// ʹ���Զ���ѯ��־λ���ȴ������Ľ��� 
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING;	// ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK;		// �����ɹ�
}

/*************************************************************************************************
*
*	�� �� ��: QSPI_Flash_ChipErase
*
*	��ڲ���: ��
*
*	�� �� ֵ: QSPI_Flash_OK - �����ɹ�
*			    W25Qxx_ERROR_Erase - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: ������Ƭ��������
*
*	˵    ��: 1.���� W25Q64JV �����ֲ�����Ĳ����ο�ʱ�䣬����ֵΪ 20s�����ֵΪ100s
*				 2.ʵ�ʵĲ����ٶȿ��ܴ���20s��Ҳ����С��20s
*				 3.flashʹ�õ�ʱ��Խ������������ʱ��Ҳ��Խ��
*
*************************************************************************************************/

uint8_t QSPI_Flash_ChipErase (void)	
{
	QSPI_CommandTypeDef s_command;		// QSPI��������
	QSPI_AutoPollingTypeDef s_config;	// ��ѯ�ȴ����ò���

	s_command.InstructionMode   	= QSPI_INSTRUCTION_1_LINE;    // 1��ָ��ģʽ
	s_command.AddressSize       	= QSPI_ADDRESS_24_BITS;       // 24λ��ַģʽ
	s_command.AlternateByteMode 	= QSPI_ALTERNATE_BYTES_NONE;  //	�޽����ֽ� 
	s_command.DdrMode           	= QSPI_DDR_MODE_DISABLE;      // ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  	= QSPI_DDR_HHC_ANALOG_DELAY;  // DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          	= QSPI_SIOO_INST_EVERY_CMD;	// ÿ�δ������ݶ�����ָ��
	s_command.AddressMode 			= QSPI_ADDRESS_NONE;       	// �޵�ַ
	s_command.DataMode 				= QSPI_DATA_NONE;             // ������
	s_command.DummyCycles 			= 0;                          // �����ڸ���
	s_command.Instruction	 		= QSPI_FLASH_BlockErase_ChipErase;       // �������������Ƭ����

	// ����дʹ��	
	if (QSPI_Flash_WriteEnable() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_WriteEnable;	// дʹ��ʧ��
	}
	// ������������
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_Erase;		 // ����ʧ��
	}

// ��ͣ�Ĳ�ѯ QSPI_FLASH_ReadStatus_REG1 �Ĵ���������ȡ����״̬�ֽ��е� QSPI_FLASH_REG1_BUSY ��ͣ����0���Ƚ�
// ��״̬�Ĵ���1�ĵ�0λ��ֻ������Busy��־λ�������ڲ���/д������/д����ʱ�ᱻ��1�����л�ͨ�Ž���Ϊ0
	
	s_config.Match           = 0;   									//	ƥ��ֵ
	s_config.MatchMode       = QSPI_MATCH_MODE_AND;	      	//	������
	s_config.Interval        = 0x10;	                     	//	��ѯ���
	s_config.AutomaticStop   = QSPI_AUTOMATIC_STOP_ENABLE;	// �Զ�ֹͣģʽ
	s_config.StatusBytesSize = 1;	                        	//	״̬�ֽ���
	s_config.Mask            = QSPI_FLASH_REG1_BUSY;	   // ������ѯģʽ�½��յ�״̬�ֽڽ������Σ�ֻ�Ƚ���Ҫ�õ���λ
	
	s_command.Instruction    = QSPI_FLASH_ReadStatus_REG1;	// ��״̬��Ϣ�Ĵ���
	s_command.DataMode       = QSPI_DATA_1_LINE;					// 1������ģʽ
	s_command.NbData         = 1;										// ���ݳ���

	// W25Q64��Ƭ�����ĵ��Ͳο�ʱ��Ϊ20s�����ʱ��Ϊ100s������ĳ�ʱ�ȴ�ֵ QSPI_ChipErase_TIMEOUT_MAX Ϊ 100S
	if (HAL_QSPI_AutoPolling(&hqspi, &s_command, &s_config, QSPI_ChipErase_TIMEOUT_MAX) != HAL_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING;	 // ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK;
}

/**********************************************************************************************************
*
*	�� �� ��: QSPI_Flash_WritePage
*
*	��ڲ���: pBuffer 		 - Ҫд�������
*				 WriteAddr 		 - Ҫд�� W25Qxx �ĵ�ַ
*				 NumByteToWrite - ���ݳ��ȣ����ֻ��256�ֽ�
*
*	�� �� ֵ: QSPI_Flash_OK 		     - д���ݳɹ�
*			    W25Qxx_ERROR_WriteEnable - дʹ��ʧ��
*				 W25Qxx_ERROR_TRANSMIT	  - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: ��ҳд�룬���ֻ��256�ֽڣ�������д��֮ǰ���������ɲ�������
*
*	˵    ��: 1.Flash��д��ʱ��Ͳ���ʱ��һ�������޶��ģ�������˵QSPI����ʱ��133M�Ϳ���������ٶȽ���д��
*				 2.���� W25Q64JV �����ֲ������ ҳ(256�ֽ�) д��ο�ʱ�䣬����ֵΪ 0.4ms�����ֵΪ3ms
*				 3.ʵ�ʵ�д���ٶȿ��ܴ���0.4ms��Ҳ����С��0.4ms
*				 4.Flashʹ�õ�ʱ��Խ����д������ʱ��Ҳ��Խ��
*				 5.������д��֮ǰ���������ɲ�������
*
***********************************************************************************************************/

uint8_t QSPI_Flash_WritePage(uint8_t* pBuffer, uint32_t WriteAddr, uint16_t NumByteToWrite)
{
	QSPI_CommandTypeDef s_command;	// QSPI��������	
	
	s_command.InstructionMode   = QSPI_INSTRUCTION_1_LINE;    		// 1��ָ��ģʽ
	s_command.AddressSize       = QSPI_ADDRESS_24_BITS;            // 24λ��ַ
	s_command.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;  		// �޽����ֽ� 
	s_command.DdrMode           = QSPI_DDR_MODE_DISABLE;     		// ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY; 		// DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;			// ÿ�δ������ݶ�����ָ��	
	s_command.AddressMode 		 = QSPI_ADDRESS_1_LINE; 				// 1�ߵ�ַģʽ
	s_command.DataMode    		 = QSPI_DATA_4_LINES;    				// 4������ģʽ
	s_command.DummyCycles 		 = 0;                    				// �����ڸ���
	s_command.NbData      		 = NumByteToWrite;      			   // ���ݳ��ȣ����ֻ��256�ֽ�
	s_command.Address     		 = WriteAddr;         					// Ҫд�� W25Qxx �ĵ�ַ
	s_command.Instruction 		 = QSPI_FLASH_QuadInputPageProgram; // 1-1-4ģʽ��(1��ָ��1�ߵ�ַ4������)��ҳ���ָ��
	
	// дʹ��
	if (QSPI_Flash_WriteEnable() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_WriteEnable;	// дʹ��ʧ��
	}
	// д����
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_TRANSMIT;		// �������ݴ���
	}
	// ��ʼ��������
	if (HAL_QSPI_Transmit(&hqspi, pBuffer, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_TRANSMIT;		// �������ݴ���
	}
	// ʹ���Զ���ѯ��־λ���ȴ�д��Ľ��� 
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING; // ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK;	// д���ݳɹ�
}

/**********************************************************************************************************
*
*	�� �� ��: QSPI_Flash_WriteBuffer
*
*	��ڲ���: pBuffer 		 - Ҫд�������
*				 WriteAddr 		 - Ҫд�� W25Qxx �ĵ�ַ
*				 NumByteToWrite - ���ݳ��ȣ�����ܳ���flashоƬ�Ĵ�С
*
*	�� �� ֵ: QSPI_Flash_OK 		     - д���ݳɹ�
*			    W25Qxx_ERROR_WriteEnable - дʹ��ʧ��
*				 W25Qxx_ERROR_TRANSMIT	  - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: д�����ݣ�����ܳ���flashоƬ�Ĵ�С���������ɲ�������
*
*	˵    ��: 1.Flash��д��ʱ��Ͳ���ʱ��һ���������޶��ģ�������˵QSPI����ʱ��133M�Ϳ���������ٶȽ���д��
*				 2.���� W25Q64JV �����ֲ������ ҳ д��ο�ʱ�䣬����ֵΪ 0.4ms�����ֵΪ3ms
*				 3.ʵ�ʵ�д���ٶȿ��ܴ���0.4ms��Ҳ����С��0.4ms
*				 4.Flashʹ�õ�ʱ��Խ����д������ʱ��Ҳ��Խ��
*				 5.������д��֮ǰ���������ɲ�������
*				 6.�ú�����ֲ�� stm32h743i_eval_qspi.c
*
**********************************************************************************************************/

uint8_t QSPI_Flash_WriteBuffer(uint8_t* pBuffer, uint32_t WriteAddr, uint32_t Size)
{	
	uint32_t end_addr, current_size, current_addr;
	uint8_t *write_data;  // Ҫд�������

	current_size = QSPI_FLASH_PageSize - (WriteAddr % QSPI_FLASH_PageSize); // ���㵱ǰҳ��ʣ��Ŀռ�

	if (current_size > Size)	// �жϵ�ǰҳʣ��Ŀռ��Ƿ��㹻д����������
	{
		current_size = Size;		// ����㹻����ֱ�ӻ�ȡ��ǰ����
	}

	current_addr = WriteAddr;		// ��ȡҪд��ĵ�ַ
	end_addr = WriteAddr + Size;	// ���������ַ
	write_data = pBuffer;			// ��ȡҪд�������

	do
	{
		// ��ҳд������
		if(QSPI_Flash_WritePage(write_data, current_addr, current_size) != QSPI_Flash_OK)
		{
			return W25Qxx_ERROR_TRANSMIT;
		}

		else // ��ҳд�����ݳɹ���������һ��д���ݵ�׼������
		{
			current_addr += current_size;	// ������һ��Ҫд��ĵ�ַ
			write_data += current_size;	// ��ȡ��һ��Ҫд������ݴ洢����ַ
			// ������һ��д���ݵĳ���
			current_size = ((current_addr + QSPI_FLASH_PageSize) > end_addr) ? (end_addr - current_addr) : QSPI_FLASH_PageSize;
		}
	}
	while (current_addr < end_addr) ; // �ж������Ƿ�ȫ��д�����

	return QSPI_Flash_OK;	// д�����ݳɹ�

}

/**********************************************************************************************************************************
*
*	�� �� ��: QSPI_Flash_ReadBuffer
*
*	��ڲ���: pBuffer 		 - Ҫ��ȡ������
*				 ReadAddr 		 - Ҫ��ȡ W25Qxx �ĵ�ַ
*				 NumByteToRead  - ���ݳ��ȣ�����ܳ���flashоƬ�Ĵ�С
*
*	�� �� ֵ: QSPI_Flash_OK 		     - �����ݳɹ�
*				 W25Qxx_ERROR_TRANSMIT	  - ����ʧ��
*				 W25Qxx_ERROR_AUTOPOLLING - ��ѯ�ȴ�����Ӧ
*
*	��������: ��ȡ���ݣ�����ܳ���flashоƬ�Ĵ�С
*
*	˵    ��: 1.Flash�Ķ�ȡ�ٶ�ȡ����QSPI��ͨ��ʱ�ӣ�����ܳ���133M
*				 2.����ʹ�õ���1-4-4ģʽ��(1��ָ��4�ߵ�ַ4������)�����ٶ�ȡָ�� Fast Read Quad I/O
*				 3.ʹ�ÿ��ٶ�ȡָ�����п����ڵģ�����ο�W25Q64JV���ֲ�  Fast Read Quad I/O  ��0xEB��ָ��
*				 4.ʵ��ʹ���У��Ƿ�ʹ��DMA�����������Ż��ȼ��Լ����ݴ洢����λ��(�ڲ� TCM SRAM ���� AXI SRAM)����Ӱ���ȡ���ٶ�
*			    5.�ڱ������У�ʹ�õ��ǿ⺯������ֱ�Ӷ�д��keil�汾5.30��������AC6.14������ȼ�Oz image size����ȡ�ٶ�Ϊ 7M�ֽ�/S ��
*		         ���ݷ��� TCM SRAM ���� AXI SRAM ���ǲ��Ľ��
*		       6.��ΪCPUֱ�ӷ�������Ĵ�����Ч�ʺܵͣ�ֱ��ʹ��HAL����ж�д�Ļ����ٶȺ�����ʹ��MDMA���ж�ȡ�����Դﵽ 58M�ֽ�/S
*	          7. W25Q64JV ���������������Ƶ��Ϊ133MHz��750��QSPI�������Ƶ��Ҳ��133MHz �����Ƕ���HAL�⺯��ֱ�Ӷ�ȡ���ԣ�
*		          ����ʱ�ӳ���15M�Ѿ���������������������ٶ�Ҫ��ߵĳ��Ͽ�����MDMA�ķ�ʽ
*
*****************************************************************************************************************FANKE************/

uint8_t QSPI_Flash_ReadBuffer(uint8_t* pBuffer, uint32_t ReadAddr, uint32_t NumByteToRead)
{
	QSPI_CommandTypeDef s_command;	// QSPI��������
	
	s_command.InstructionMode   = QSPI_INSTRUCTION_1_LINE;    		// 1��ָ��ģʽ
	s_command.AddressSize       = QSPI_ADDRESS_24_BITS;            // 24λ��ַ
	s_command.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;  		// �޽����ֽ� 
	s_command.DdrMode           = QSPI_DDR_MODE_DISABLE;     		// ��ֹDDRģʽ
	s_command.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY; 		// DDRģʽ�������ӳ٣������ò���
	s_command.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;			// ÿ�δ������ݶ�����ָ��	
	s_command.AddressMode 		 = QSPI_ADDRESS_4_LINES; 				// 4�ߵ�ַģʽ
	s_command.DataMode    		 = QSPI_DATA_4_LINES;    				// 4������ģʽ
	s_command.DummyCycles 		 = 6;                    				// �����ڸ���
	s_command.NbData      		 = NumByteToRead;      			   	// ���ݳ��ȣ�����ܳ���flashоƬ�Ĵ�С
	s_command.Address     		 = ReadAddr;         					// Ҫ��ȡ W25Qxx �ĵ�ַ
	s_command.Instruction 		 = QSPI_FLASH_FastReadQuad_IO; 		// 1-4-4ģʽ��(1��ָ��4�ߵ�ַ4������)�����ٶ�ȡָ��
	
	// ���Ͷ�ȡ����
	if (HAL_QSPI_Command(&hqspi, &s_command, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_TRANSMIT;		// �������ݴ���
	}

	//	��������
	
	if (HAL_QSPI_Receive(&hqspi, pBuffer, HAL_QPSI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
	{
		return W25Qxx_ERROR_TRANSMIT;		// �������ݴ���
	}

	// ʹ���Զ���ѯ��־λ���ȴ����յĽ��� 
	if (QSPI_Flash_AutoPollingMemReady() != QSPI_Flash_OK)
	{
		return W25Qxx_ERROR_AUTOPOLLING; // ��ѯ�ȴ�����Ӧ
	}
	return QSPI_Flash_OK;	// ��ȡ���ݳɹ�
}
