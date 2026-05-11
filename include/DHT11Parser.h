#pragma once

class DHT11Parser:public IParser{
public:
    int parser(const std::vector<uint8_t>& input,std::vector<CollectData>& output) override;
    std::string getProtocolType() const override {return "DHT11";}

private:
    uint8_t calcCheckSum(uint8_t temp,uint8_t humi);
    std::string m_lineBuffer;
}