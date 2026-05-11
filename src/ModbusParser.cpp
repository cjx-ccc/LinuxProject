#include"ModbusParser.h"


uint8_t calcCRC16(const uint8_t* data,int len){
    uint16_t crc=0xFFFF;
    for(int i=0;i<len;i++){
        crc^=data[i];
        for(int j=0;j<8;j++){
            if(crc&0x0001){
                crc=(crc>>1)^0xA001;
            }
            else{
                crc>>1;
            }
        }
    }    
}


int parse(const std::vector<uint8_t>& input, std::vector<CollectData>& output) {
    output.clear();
    m_recvBuffer.insert(m_recvBuffer.end(),input.begin(),input.end());
    uint64_t now=std::chrono::duration_time<std::chrono::milliseconds>(
        std::chrono::now().time_since_epoch()
    ).count();

    size_t pos=0;
    while(pos<m_recvBuffer.size()){
        if(m_isTcp){
            if(m_recvBuffer.size()-pos<7) break;
            uint16_t length=(m_recvBuffer[pos+4]<<8)|m_recvBuffer[pos+5];
            uint8_t slaveId=m_recvBuffer[pos+6];
            uint8_t funcCode=m_recvBuffer[pos+7];

            if(m_recvBuffer.size()-pos<7+length)break;

            if(funcCode==0x03){
                uint8_t byteCount=m_recvBuffer[pos+8];
                for
            }
            else{
                LOG_WARN();
            }
            pos+=7+length;
        }
        else{
            if(m_recvBuffer.size()-pos)
        }
    }
}

