#ifndef QSPI_FLASH_H
#define QSPI_FLASH_H

#include "stm32h7xx_hal.h"


/*----------------------------------------------- ���������� -------------------------------------------*/

#define QSPI_Flash_OK           			0		// W25Qxxͨ������
#define W25Qxx_ERROR_INIT         		1		// ��ʼ������
#define W25Qxx_ERROR_WriteEnable      2		// дʹ�ܴ���
#define W25Qxx_ERROR_AUTOPOLLING      3		// ��ѯ�ȴ���������Ӧ
#define W25Qxx_ERROR_Erase         		4		// ��������
#define W25Qxx_ERROR_TRANSMIT         5		// �������
#define W25Qxx_ERROR_MemoryMapped			6    // �ڴ�ӳ��ģʽ����

#define QSPI_FLASH_EnableReset  		0x66		// ʹ�ܸ�λ
#define QSPI_FLASH_ResetDevice   		0x99		// ��λ����
#define QSPI_FLASH_JedecID 					0x9F		// JEDEC ID  
#define QSPI_FLASH_WriteEnable			0X06		// дʹ��

#define QSPI_FLASH_SectorErase 			0x20		// ����������4K�ֽڣ� �ο�����ʱ�� 45ms
#define QSPI_FLASH_BlockErase_32K 	0x52		// �������  32K�ֽڣ��ο�����ʱ�� 120ms
#define QSPI_FLASH_BlockErase_64K 	0xD8		// �������  64K�ֽڣ��ο�����ʱ�� 150ms
#define QSPI_FLASH_BlockErase_ChipErase 			0xC7		// ��Ƭ�������ο�����ʱ�� 20S

#define QSPI_FLASH_QuadInputPageProgram  	0x32  		// 1-1-4ģʽ��(1��ָ��1�ߵ�ַ4������)��ҳ���ָ��ο�д��ʱ�� 0.4ms 
#define QSPI_FLASH_FastReadQuad_IO       	0xEB  		// 1-4-4ģʽ��(1��ָ��4�ߵ�ַ4������)�����ٶ�ȡָ��

#define QSPI_FLASH_ReadStatus_REG1		0X05			// ��״̬�Ĵ���1
#define QSPI_FLASH_REG1_BUSY  				0x01			// ��״̬�Ĵ���1�ĵ�0λ��ֻ������Busy��־λ�������ڲ���/д������/д����ʱ�ᱻ��1
#define QSPI_FLASH_REG1_WEL  					0x02			// ��״̬�Ĵ���1�ĵ�1λ��ֻ������WELдʹ�ܱ�־λ���ñ�־λΪ1ʱ���������Խ���д����

#define QSPI_FLASH_PageSize       		256					// ҳ��С��256�ֽ�
#define QSPI_FLASH_FlashSize       		0x1000000		// W25Q64��С��8M�ֽ�
#define QSPI_FLASH_ID           			0Xef4018    // W25Q64 JEDEC ID
#define QSPI_ChipErase_TIMEOUT_MAX		200000U			// ��ʱ�ȴ�ʱ�䣬W25Q64��Ƭ�����������ʱ����100S
#define QSPI_Mem_Addr									0x90000000 	// �ڴ�ӳ��ģʽ�ĵ�ַ

/*----------------------------------------------- �������ú� ------------------------------------------*/

#define QUADSPI_CLK_PIN									GPIO_PIN_2					
#define	QUADSPI_CLK_PORT								GPIOB	
#define	QUADSPI_CLK_AF									GPIO_AF9_QUADSPI
#define GPIO_QUADSPI_CLK_ENABLE      		__HAL_RCC_GPIOB_CLK_ENABLE()

#define QUADSPI_BK1_NCS_PIN							GPIO_PIN_10
#define	QUADSPI_BK1_NCS_PORT						GPIOB
#define	QUADSPI_BK1_NCS_AF							GPIO_AF9_QUADSPI
#define GPIO_QUADSPI_BK1_NCS_ENABLE   	__HAL_RCC_GPIOB_CLK_ENABLE()

#define QUADSPI_BK1_IO0_PIN							GPIO_PIN_11
#define	QUADSPI_BK1_IO0_PORT						GPIOD
#define	QUADSPI_BK1_IO0_AF							GPIO_AF9_QUADSPI
#define GPIO_QUADSPI_BK1_IO0_ENABLE   	__HAL_RCC_GPIOD_CLK_ENABLE()

#define QUADSPI_BK1_IO1_PIN							GPIO_PIN_12
#define	QUADSPI_BK1_IO1_PORT						GPIOD
#define	QUADSPI_BK1_IO1_AF							GPIO_AF9_QUADSPI
#define GPIO_QUADSPI_BK1_IO1_ENABLE   	__HAL_RCC_GPIOD_CLK_ENABLE()

#define QUADSPI_BK1_IO2_PIN							GPIO_PIN_2
#define	QUADSPI_BK1_IO2_PORT						GPIOE
#define	QUADSPI_BK1_IO2_AF							GPIO_AF9_QUADSPI
#define GPIO_QUADSPI_BK1_IO2_ENABLE   	__HAL_RCC_GPIOE_CLK_ENABLE()

#define QUADSPI_BK1_IO3_PIN							GPIO_PIN_13
#define	QUADSPI_BK1_IO3_PORT						GPIOD
#define	QUADSPI_BK1_IO3_AF							GPIO_AF9_QUADSPI
#define GPIO_QUADSPI_BK1_IO3_ENABLE   	__HAL_RCC_GPIOD_CLK_ENABLE()


/*----------------------------------------------- �������� ---------------------------------------------------*/

uint8_t	QSPI_Flash_Init(void);						// W25Qxx��ʼ��
uint8_t 	QSPI_Flash_Reset(void);						// ��λ����
uint32_t QSPI_Flash_ReadID(void);					// ��ȡ����ID
uint8_t 	QSPI_Flash_MemoryMappedMode(void);		// �����ڴ�ӳ��ģʽ
	
uint8_t 	QSPI_Flash_SectorErase(uint32_t SectorAddress);				// ����������4K�ֽڣ� �ο�����ʱ�� 45ms
uint8_t 	QSPI_Flash_BlockErase_32K (uint32_t SectorAddress);		// �������  32K�ֽڣ��ο�����ʱ�� 120ms
uint8_t 	QSPI_Flash_BlockErase_64K (uint32_t SectorAddress);		// �������  64K�ֽڣ��ο�����ʱ�� 150ms��ʵ��ʹ�ý���ʹ��64K������������ʱ�����
uint8_t 	QSPI_Flash_ChipErase (void);                         	// ��Ƭ�������ο�����ʱ�� 20S

uint8_t	QSPI_Flash_WritePage(uint8_t* pBuffer, uint32_t WriteAddr, uint16_t NumByteToWrite);	// ��ҳд�룬���256�ֽ�
uint8_t	QSPI_Flash_WriteBuffer(uint8_t* pData, uint32_t WriteAddr, uint32_t Size);						// д�����ݣ�����ܳ���flashоƬ�Ĵ�С
uint8_t 	QSPI_Flash_ReadBuffer(uint8_t* pBuffer, uint32_t ReadAddr, uint32_t NumByteToRead);		// ��ȡ���ݣ�����ܳ���flashоƬ�Ĵ�С

#endif





