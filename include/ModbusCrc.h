#pragma once
#include <cstdint>
#include <vector>

// Modbus RTU CRC16 (多项式 0xA001，初值 0xFFFF)
uint16_t modbusCrc16(const uint8_t* data, int len);
void modbusAppendCrc(std::vector<uint8_t>& frame);
bool modbusVerifyRtuCrc(const uint8_t* frame, int len);
