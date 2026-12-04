/*
 * USB CDC virtual serial transport.
 *
 * Provide a byte stream through the ST CDC class and STM32F103 full-speed
 * USB peripheral. Future CLI and telemetry clients can use the same stream.
 */

#include "middle/usb_cdc.h"
#include "init.h"

#include "b6neo_hardware.h"
#include "stm32f1xx_hal.h"
#include "usbd_cdc.h"
#include "usbd_core.h"

/* Shared test VID/PID from pid.codes for private development. */
#define USB_VENDOR_ID  0x1209U
#define USB_PRODUCT_ID 0x0001U

static USBD_HandleTypeDef usb_device;
static PCD_HandleTypeDef usb_pcd;
static USBD_CDC_HandleTypeDef cdc_class;
static bool cdc_class_allocated;

static uint8_t tx_packet[CDC_DATA_FS_IN_PACKET_SIZE];
static uint8_t rx_packet[CDC_DATA_FS_OUT_PACKET_SIZE];
static size_t rx_count;
static size_t rx_offset;

/* CDC line coding reports 115200 baud, one stop bit, no parity, eight bits. */
static uint8_t line_coding[] = {0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08};

static uint8_t device_descriptor[USB_LEN_DEV_DESC] = {
    USB_LEN_DEV_DESC, USB_DESC_TYPE_DEVICE,
    0x00, 0x02,                                     /* USB 2.0 */
    0x02, 0x00, 0x00,                               /* Communications device */
    USB_MAX_EP0_SIZE,
    LOBYTE(USB_VENDOR_ID), HIBYTE(USB_VENDOR_ID),
    LOBYTE(USB_PRODUCT_ID), HIBYTE(USB_PRODUCT_ID),
    0x00, 0x01,                                     /* Device release 1.00 */
    0x00, USBD_IDX_PRODUCT_STR, 0x00,                /* String indices */
    0x01,                                           /* One configuration */
};

static uint8_t *get_device_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    (void)speed;
    *length = sizeof(device_descriptor);
    return device_descriptor;
}

static uint8_t *get_language_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    static uint8_t descriptor[] = {4U, USB_DESC_TYPE_STRING, 0x09, 0x04};

    (void)speed;
    *length = sizeof(descriptor);
    return descriptor;
}

static uint8_t *get_product_descriptor(USBD_SpeedTypeDef speed, uint16_t *length)
{
    static uint8_t product_name[] = "B6neo CDC";
    static uint8_t descriptor[2U * sizeof(product_name)];

    (void)speed;
    USBD_GetString(product_name, descriptor, length);
    return descriptor;
}

static USBD_DescriptorsTypeDef descriptors = {
    .GetDeviceDescriptor = get_device_descriptor,
    .GetLangIDStrDescriptor = get_language_descriptor,
    .GetProductStrDescriptor = get_product_descriptor,
};

static int8_t cdc_init(void)
{
    rx_count = 0U;
    rx_offset = 0U;
    return (int8_t)USBD_CDC_SetRxBuffer(&usb_device, rx_packet);
}

static int8_t cdc_deinit(void)
{
    rx_count = 0U;
    rx_offset = 0U;
    return USBD_OK;
}

static int8_t cdc_control(uint8_t request, uint8_t *buffer, uint16_t length)
{
    if (request == CDC_SET_LINE_CODING && length == sizeof(line_coding))
    {
        memcpy(line_coding, buffer, sizeof(line_coding));
    }
    else if (request == CDC_GET_LINE_CODING)
    {
        size_t count = length < sizeof(line_coding) ? length : sizeof(line_coding);
        memcpy(buffer, line_coding, count);
    }
    return USBD_OK;
}

static int8_t cdc_receive(uint8_t *buffer, uint32_t *length)
{
    (void)buffer;
    rx_offset = 0U;
    rx_count = *length;

    if (rx_count == 0U)
    {
        return (int8_t)USBD_CDC_ReceivePacket(&usb_device);
    }
    return USBD_OK;
}

static USBD_CDC_ItfTypeDef cdc_interface = {
    .Init = cdc_init,
    .DeInit = cdc_deinit,
    .Control = cdc_control,
    .Receive = cdc_receive,
};

bool usb_cdc_init(void)
{
    if (USBD_Init(&usb_device, &descriptors, 0U) != USBD_OK)
    {
        return false;
    }
    if (USBD_RegisterClass(&usb_device, &USBD_CDC) == USBD_OK &&
        USBD_CDC_RegisterInterface(&usb_device, &cdc_interface) == USBD_OK &&
        USBD_Start(&usb_device) == USBD_OK)
    {
        return true;
    }

    (void)USBD_DeInit(&usb_device);
    return false;
}

size_t usb_cdc_write(const void *data, size_t length)
{
    size_t accepted = 0U;
    uint32_t irq_state = __get_PRIMASK();
    __disable_irq();

    /* The USB ISR can deconfigure the device or complete an IN packet. */
    USBD_CDC_HandleTypeDef *cdc = usb_device.pClassDataCmsit[0];
    if (length != 0U && usb_device.dev_state == USBD_STATE_CONFIGURED &&
        cdc != NULL && cdc->TxState == 0U)
    {
        size_t count = length < sizeof(tx_packet) ? length : sizeof(tx_packet);
        memcpy(tx_packet, data, count);
        (void)USBD_CDC_SetTxBuffer(&usb_device, tx_packet, (uint32_t)count);
        if (USBD_CDC_TransmitPacket(&usb_device) == USBD_OK)
        {
            accepted = count;
        }
    }

    __set_PRIMASK(irq_state);
    return accepted;
}

size_t usb_cdc_read(void *data, size_t length)
{
    size_t count = 0U;
    uint32_t irq_state = __get_PRIMASK();
    __disable_irq();

    if (length != 0U && usb_device.dev_state == USBD_STATE_CONFIGURED && rx_offset < rx_count)
    {
        const size_t available = rx_count - rx_offset;
        count = length < available ? length : available;
        memcpy(data, rx_packet + rx_offset, count);
        rx_offset += count;
        if (rx_offset == rx_count)
        {
            /* Hold off the next OUT packet until this one has been read. */
            (void)USBD_CDC_ReceivePacket(&usb_device);
        }
    }

    __set_PRIMASK(irq_state);
    return count;
}

/* The single CDC class is the only middleware allocation on this device. */
void *usb_device_allocate(size_t size)
{
    if (size != sizeof(cdc_class) || cdc_class_allocated)
    {
        return NULL;
    }
    cdc_class_allocated = true;
    return &cdc_class;
}

void usb_device_release(void *memory)
{
    if (memory == &cdc_class)
    {
        cdc_class_allocated = false;
    }
}

/* STM32F103 USB FS adapter for the middleware. */
static USBD_StatusTypeDef usb_status(HAL_StatusTypeDef status)
{
    switch (status)
    {
    case HAL_OK:
        return USBD_OK;
    case HAL_BUSY:
        return USBD_BUSY;
    default:
        return USBD_FAIL;
    }
}

USBD_StatusTypeDef USBD_LL_Init(USBD_HandleTypeDef *device)
{
    /* Byte offsets in the 512-byte packet RAM. The BTABLE occupies 0x00-0x3F. */
    static const struct {
        uint8_t endpoint;
        uint16_t offset;
    } pma_buffers[] = {
        {0x00U,      0x040U},  /* EP0 OUT */
        {0x80U,      0x080U},  /* EP0 IN */
        {CDC_OUT_EP, 0x0C0U},
        {CDC_IN_EP,  0x100U},
        {CDC_CMD_EP, 0x140U},
    };

    usb_pcd.Instance = USB;
    usb_pcd.Init.dev_endpoints = 3U;
    usb_pcd.Init.speed = PCD_SPEED_FULL;
    usb_pcd.Init.ep0_mps = PCD_EP0MPS_64;
    usb_pcd.Init.phy_itface = PCD_PHY_EMBEDDED;
    usb_pcd.pData = device;
    device->pData = &usb_pcd;

    if (HAL_PCD_Init(&usb_pcd) != HAL_OK)
    {
        (void)HAL_PCD_DeInit(&usb_pcd);
        return USBD_FAIL;
    }
    for (size_t i = 0; i < sizeof(pma_buffers) / sizeof(pma_buffers[0]); ++i)
    {
        if (HAL_PCDEx_PMAConfig(&usb_pcd, pma_buffers[i].endpoint, PCD_SNG_BUF,
                               pma_buffers[i].offset) != HAL_OK)
        {
            (void)HAL_PCD_DeInit(&usb_pcd);
            return USBD_FAIL;
        }
    }
    return USBD_OK;
}

USBD_StatusTypeDef USBD_LL_DeInit(USBD_HandleTypeDef *device)
{
    return usb_status(HAL_PCD_DeInit(device->pData));
}

USBD_StatusTypeDef USBD_LL_Start(USBD_HandleTypeDef *device)
{
    /* Give the host time to see the detach before releasing D+. */
    HAL_Delay(20U);
    HAL_NVIC_ClearPendingIRQ(USB_LP_CAN1_RX0_IRQn);
    USBD_StatusTypeDef status = usb_status(HAL_PCD_Start(device->pData));
    if (status == USBD_OK)
    {
        HAL_NVIC_EnableIRQ(USB_LP_CAN1_RX0_IRQn);
    }
    return status;
}

USBD_StatusTypeDef USBD_LL_Stop(USBD_HandleTypeDef *device)
{
    HAL_NVIC_DisableIRQ(USB_LP_CAN1_RX0_IRQn);
    return usb_status(HAL_PCD_Stop(device->pData));
}

USBD_StatusTypeDef USBD_LL_OpenEP(USBD_HandleTypeDef *device, uint8_t address,
                                 uint8_t type, uint16_t max_packet)
{
    return usb_status(HAL_PCD_EP_Open(device->pData, address, max_packet, type));
}

USBD_StatusTypeDef USBD_LL_CloseEP(USBD_HandleTypeDef *device, uint8_t address)
{
    return usb_status(HAL_PCD_EP_Close(device->pData, address));
}

USBD_StatusTypeDef USBD_LL_FlushEP(USBD_HandleTypeDef *device, uint8_t address)
{
    return usb_status(HAL_PCD_EP_Flush(device->pData, address));
}

static bool usb_endpoint_exists(uint8_t address)
{
    /* Endpoint addresses for halt requests are supplied by the host. */
    return address == 0x00U || address == 0x80U ||
           address == CDC_OUT_EP || address == CDC_IN_EP || address == CDC_CMD_EP;
}

USBD_StatusTypeDef USBD_LL_StallEP(USBD_HandleTypeDef *device, uint8_t address)
{
    if (!usb_endpoint_exists(address))
    {
        return USBD_FAIL;
    }
    return usb_status(HAL_PCD_EP_SetStall(device->pData, address));
}

USBD_StatusTypeDef USBD_LL_ClearStallEP(USBD_HandleTypeDef *device, uint8_t address)
{
    if (!usb_endpoint_exists(address))
    {
        return USBD_FAIL;
    }
    return usb_status(HAL_PCD_EP_ClrStall(device->pData, address));
}

uint8_t USBD_LL_IsStallEP(USBD_HandleTypeDef *device, uint8_t address)
{
    PCD_HandleTypeDef *pcd = device->pData;
    if (!usb_endpoint_exists(address))
    {
        return 0U;
    }
    const uint8_t endpoint = address & 0x7FU;
    return (address & 0x80U) != 0U ? pcd->IN_ep[endpoint].is_stall : pcd->OUT_ep[endpoint].is_stall;
}

USBD_StatusTypeDef USBD_LL_SetUSBAddress(USBD_HandleTypeDef *device, uint8_t address)
{
    return usb_status(HAL_PCD_SetAddress(device->pData, address));
}

USBD_StatusTypeDef USBD_LL_Transmit(USBD_HandleTypeDef *device, uint8_t endpoint,
                                   uint8_t *data, uint32_t length)
{
    return usb_status(HAL_PCD_EP_Transmit(device->pData, endpoint, data, length));
}

USBD_StatusTypeDef USBD_LL_PrepareReceive(USBD_HandleTypeDef *device, uint8_t endpoint,
                                         uint8_t *data, uint32_t length)
{
    return usb_status(HAL_PCD_EP_Receive(device->pData, endpoint, data, length));
}

uint32_t USBD_LL_GetRxDataSize(USBD_HandleTypeDef *device, uint8_t endpoint)
{
    return HAL_PCD_EP_GetRxCount(device->pData, endpoint);
}

void USBD_LL_Delay(uint32_t delay_ms)
{
    HAL_Delay(delay_ms);
}

void HAL_PCD_MspInit(PCD_HandleTypeDef *pcd)
{
    GPIO_InitTypeDef dm = {
        .Pin = B6NEO_USB_DM_PIN,
        .Mode = GPIO_MODE_INPUT,
        .Pull = GPIO_NOPULL,
    };

    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_Init(B6NEO_USB_DM_PORT, &dm);
    __HAL_RCC_USB_CLK_ENABLE();
    __HAL_RCC_USB_FORCE_RESET();
    __HAL_RCC_USB_RELEASE_RESET();
    HAL_PCDEx_SetConnectionState(pcd, 0U);
    HAL_NVIC_SetPriority(USB_LP_CAN1_RX0_IRQn, 5U, 0U);
}

void HAL_PCD_MspDeInit(PCD_HandleTypeDef *pcd)
{
    HAL_NVIC_DisableIRQ(USB_LP_CAN1_RX0_IRQn);
    HAL_PCDEx_SetConnectionState(pcd, 0U);
    __HAL_RCC_USB_CLK_DISABLE();
}

void HAL_PCDEx_SetConnectionState(PCD_HandleTypeDef *pcd, uint8_t connected)
{
    /* This detach pulse assumes an external D+ pull-up and a path from PA12 to the connector.
     * The RS2228 route, switch controls and pull-up location need tracing.
     * See docs/reverse-engineering-notes.md. */
    GPIO_InitTypeDef dp = {
        .Pin = B6NEO_USB_DP_PIN,
        .Mode = connected ? GPIO_MODE_INPUT : GPIO_MODE_OUTPUT_OD,
        .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };

    (void)pcd;
    if (!connected)
    {
        HAL_GPIO_WritePin(B6NEO_USB_DP_PORT, B6NEO_USB_DP_PIN, GPIO_PIN_RESET);
    }
    HAL_GPIO_Init(B6NEO_USB_DP_PORT, &dp);
}

void USB_LP_CAN1_RX0_IRQHandler(void)
{
    HAL_PCD_IRQHandler(&usb_pcd);
}

void HAL_PCD_SetupStageCallback(PCD_HandleTypeDef *pcd)
{
    (void)USBD_LL_SetupStage(pcd->pData, (uint8_t *)pcd->Setup);
}

void HAL_PCD_DataOutStageCallback(PCD_HandleTypeDef *pcd, uint8_t endpoint)
{
    (void)USBD_LL_DataOutStage(pcd->pData, endpoint, pcd->OUT_ep[endpoint].xfer_buff);
}

void HAL_PCD_DataInStageCallback(PCD_HandleTypeDef *pcd, uint8_t endpoint)
{
    (void)USBD_LL_DataInStage(pcd->pData, endpoint, pcd->IN_ep[endpoint].xfer_buff);
}

void HAL_PCD_ResetCallback(PCD_HandleTypeDef *pcd)
{
    (void)USBD_LL_SetSpeed(pcd->pData, USBD_SPEED_FULL);
    (void)USBD_LL_Reset(pcd->pData);
}

void HAL_PCD_SOFCallback(PCD_HandleTypeDef *pcd)
{
    (void)USBD_LL_SOF(pcd->pData);
}

void HAL_PCD_SuspendCallback(PCD_HandleTypeDef *pcd)
{
    (void)USBD_LL_Suspend(pcd->pData);
}

void HAL_PCD_ResumeCallback(PCD_HandleTypeDef *pcd)
{
    (void)USBD_LL_Resume(pcd->pData);
}

/* Stock v2.17 PCD callbacks retained for porting review. The raw handle
 * offsets describe the stock layout. The suspend callback also shows
 * the original conditional Cortex-M sleep configuration. */

void stock_HAL_PCD_DataInStageCallback(int pcd_handle_addr,int endpoint_number)

{
  USBD_LL_DataInStage(*(undefined4 *)(pcd_handle_addr + 0x2e8),endpoint_number,
               *(undefined4 *)(pcd_handle_addr + endpoint_number * 0x28 + 0x3c));
  return;
}

void stock_HAL_PCD_DataOutStageCallback(int pcd_handle_addr,int endpoint_number)

{
  USBD_LL_DataOutStage(*(undefined4 *)(pcd_handle_addr + 0x2e8),endpoint_number,
               *(undefined4 *)(pcd_handle_addr + endpoint_number * 0x28 + 0x17c));
  return;
}

void stock_HAL_PCD_ResetCallback(int pcd_handle_addr)

{
  if (*(int *)(pcd_handle_addr + 8) != 2) {
    fatal_error_handler();
  }
  USBD_LL_SetSpeed(*(undefined4 *)(pcd_handle_addr + 0x2e8),1);
  USBD_LL_Reset(*(undefined4 *)(pcd_handle_addr + 0x2e8));
  return;
}

void stock_HAL_PCD_ResumeCallback(int pcd_handle_addr)

{
  USBD_LL_Resume(*(undefined4 *)(pcd_handle_addr + 0x2e8));
  return;
}

void stock_HAL_PCD_SOFCallback(int pcd_handle_addr)

{
  USBD_LL_SOF(*(undefined4 *)(pcd_handle_addr + 0x2e8));
  return;
}

void stock_HAL_PCD_SetupStageCallback(int pcd_handle_addr)

{
  USBD_LL_SetupStage(*(undefined4 *)(pcd_handle_addr + 0x2e8),pcd_handle_addr + 0x2b0);
  return;
}

void stock_HAL_PCD_SuspendCallback(int pcd_handle_addr)

{
  USBD_LL_Suspend(*(undefined4 *)(pcd_handle_addr + 0x2e8));
  if (*(int *)(pcd_handle_addr + 0x18) != 0) {
    SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk | SCB_SCR_SLEEPONEXIT_Msk;
  }
  return;
}

/* Stock status values. The active CDC adapter uses the current middleware enum. */
static uint32_t usb_map_hal_to_device_status(HAL_StatusTypeDef hal_status)

{
  uint32_t usb_status;

  if (hal_status == HAL_OK) {
    usb_status = 0;
  }
  else if (hal_status == HAL_ERROR) {
    usb_status = 2;
  }
  else if (hal_status == HAL_BUSY) {
    usb_status = 1;
  }
  else if (hal_status == HAL_TIMEOUT) {
    usb_status = 2;
  }
  else {
    usb_status = 2;
  }
  return usb_status;
}

uint32_t stock_USBD_LL_ClearStallEP(int usb_device_addr,undefined4 endpoint_address)

{
  const HAL_StatusTypeDef hal_status = HAL_PCD_EP_ClrStall(*(undefined4 *)(usb_device_addr + 0x2c0),endpoint_address);
  return usb_map_hal_to_device_status(hal_status);
}

undefined1 stock_USBD_LL_IsStallEP(int usb_device_addr,uint endpoint_address)

{
  undefined1 uVar1;

  if ((endpoint_address & 0x80) == 0x80) {
    uVar1 = *(undefined1 *)(*(int *)(usb_device_addr + 0x2c0) + (endpoint_address & 0x7f) * 0x28 + 0x2a);
  }
  else {
    uVar1 = *(undefined1 *)(*(int *)(usb_device_addr + 0x2c0) + (endpoint_address & 0x7f) * 0x28 + 0x16a);
  }
  return uVar1;
}

uint32_t stock_USBD_LL_OpenEP(int usb_device_addr,undefined4 endpoint_address,undefined4 max_packet_size,undefined4 endpoint_type)

{
  const HAL_StatusTypeDef hal_status = HAL_PCD_EP_Open(*(undefined4 *)(usb_device_addr + 0x2c0),endpoint_address,endpoint_type,max_packet_size);
  return usb_map_hal_to_device_status(hal_status);
}

uint32_t stock_USBD_LL_PrepareReceive(int usb_device_addr,undefined4 endpoint_address,undefined4 transfer_buffer,undefined4 transfer_length)

{
  const HAL_StatusTypeDef hal_status = HAL_PCD_EP_Receive(*(undefined4 *)(usb_device_addr + 0x2c0),endpoint_address,transfer_buffer,transfer_length);
  return usb_map_hal_to_device_status(hal_status);
}

uint32_t stock_USBD_LL_SetUSBAddress(int usb_device_addr,undefined4 device_address)

{
  const HAL_StatusTypeDef hal_status = HAL_PCD_SetAddress(*(undefined4 *)(usb_device_addr + 0x2c0),device_address);
  return usb_map_hal_to_device_status(hal_status);
}

uint32_t stock_USBD_LL_StallEP(int usb_device_addr,undefined4 endpoint_address)

{
  const HAL_StatusTypeDef hal_status = HAL_PCD_EP_SetStall(*(undefined4 *)(usb_device_addr + 0x2c0),endpoint_address);
  return usb_map_hal_to_device_status(hal_status);
}

uint32_t stock_USBD_LL_Transmit(int usb_device_addr,undefined4 endpoint_address,undefined4 transfer_buffer,undefined4 transfer_length)

{
  const HAL_StatusTypeDef hal_status = HAL_PCD_EP_Transmit(*(undefined4 *)(usb_device_addr + 0x2c0),endpoint_address,transfer_buffer,transfer_length);
  return usb_map_hal_to_device_status(hal_status);
}
