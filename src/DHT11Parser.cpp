#include"DHT11Parser.h"

uint8_t DHT11Parser::calcCheckSum(uint8_t temp,uint8_t humi){
    return (temp+humi)&0xFF;
}

int DHT11Parser::parser(const std::vector<uint8_t>& input,std::vector<CollectData>& output){
    output.clear();
    uint64_t now=std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::now().time_since_epoch()
    ).count();

    for(uint8_t ch:input){
        if(ch=='\n'){
            if(m_lineBuffer.empty()) continue;

            int tempInt=0,humiInt=0,recvCheck=0;
            float temp=0.0f,humi=0.0f;
            int ret=sscanf(m_lineBuffer.c_str(),"T:%d,H:%d,CHK:%x",&tempInt,&humiInt,&recvCheck);
            if(ret!=3){
                ret=sscanf(lineBuffer.c_str(),"T:%f,H:%f,CHK:%x",&temp,&humi,&recvCheck);
                if(ret!=3){
                    LOG_WARN();
                    m_lineBuffer.clear();
                    continue;
                }
                tempInt=(int)temp;
                humiInt=(int)humi;
            }
            else{
                temp=(float)tempInt;
                humi=(float)humiInt;
            }

            uint8_t calcCheck=calcCheckSum(tempInt,humiInt);
            if(calcCheck!=recvCheck){
                LOG_WARN();
                m_lineBuffer.clear();
                continue;
            }

            CollectData tempData;
            tempData.timestamp = now;
            tempData.deviceAddr = "DHT11_01";
            tempData.sensorType = "Temperature";
            tempData.value = temp;
            tempData.unit = "℃";
            tempData.isValid = true;
            output.push_back(tempData);

            // 生成湿度数据
            CollectData humiData;
            humiData.timestamp = now;
            humiData.deviceAddr = "DHT11_01";
            humiData.sensorType = "Humidity";
            humiData.value = humi;
            humiData.unit = "%RH";
            humiData.isValid = true;
            output.push_back(humiData);

            m_lineBuffer.clear();
        }
        else if(ch!='\r'){
            m_lineBuffer+=ch;
        }
    }
    return output.size();
}


