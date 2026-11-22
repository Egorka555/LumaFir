#include "ota_session.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

using namespace gyvertwink;
struct Sink {
    static size_t length, written;
    static unsigned committed, cancelled;
    bool begin(size_t size) { length=size; written=0; return true; }
    bool write(uint8_t*,size_t count) { written+=count; return written<=length; }
    bool finish() { ++committed; return written==length; }
    void cancel() { ++cancelled; assert(written<length); }
};
size_t Sink::length, Sink::written;
unsigned Sink::committed, Sink::cancelled;

struct TestHash {
    uint8_t value;
    void begin() { value=0; }
    void add(const uint8_t* data,size_t n) { while (n--) value ^= *data++; }
    void finish(uint8_t* digest) { memset(digest,value,32); }
};

using Session=OtaSession<Sink,TestHash>;

static std::string hex(const uint8_t* bytes,size_t n) {
    const char* digits="0123456789abcdef";
    std::string result;
    for (size_t i=0;i<n;++i) {
        result+=digits[bytes[i]>>4];
        result+=digits[bytes[i]&15];
    }
    return result;
}

int main() {
    std::vector<uint8_t> bytes(otaAppHeader+37*4);
    const uint8_t header[]={0xe9,1,2,0x40};
    memcpy(bytes.data(),header,4);
    memcpy(bytes.data()+otaAppHeader,header,4);
    const std::string correct(64,'0');
    Session session;
    assert(session.begin(123,correct.c_str(),64,0)==OtaResult::Invalid);
    assert(session.begin(otaMaxImage+4,correct.c_str(),64,0)==OtaResult::Invalid);
    const auto begin=[&](const std::string& digest,uint32_t now) {
        assert(session.begin(bytes.size(),digest.c_str(),digest.size(),now)==OtaResult::Ok);
    };
    const auto upload=[&](uint32_t now) {
        for (size_t offset=0;offset<bytes.size();offset+=otaChunkSize) {
            const auto part=hex(bytes.data()+offset,std::min(otaChunkSize,bytes.size()-offset));
            const auto result=session.append(offset,part.c_str(),part.size(),now);
            if (result!=OtaResult::Ok) return result;
        }
        return OtaResult::Ok;
    };
    begin(correct,100);
    assert(session.begin(bytes.size(),correct.c_str(),64,100)==OtaResult::Busy);
    assert(session.commit(101)==OtaResult::Offset);
    assert(session.append(1024,"abcd",4,102)==OtaResult::Offset);
    assert(session.append(0,"abcd",4,102)==OtaResult::Invalid);
    session.poll(30100,true);
    assert(!session.active() && Sink::cancelled==1);
    begin(correct,500);
    session.poll(502,false);
    assert(!session.active() && Sink::cancelled==2);
    begin(std::string(64,'1'),1000);
    assert(upload(1100)==OtaResult::Hash);
    assert(!session.active() && Sink::committed==0);
    begin(correct,2000);
    assert(upload(2100)==OtaResult::Ok);
    assert(session.offset()==bytes.size() && Sink::written==otaAppHeader);
    session.cancel();
    assert(!session.active() && Sink::committed==0);
    bytes[otaAppHeader]=0;
    begin(correct,3000);
    assert(upload(3100)==OtaResult::Image && !session.active());
    bytes[otaAppHeader]=header[0];
    begin(correct,4000);
    assert(upload(4100)==OtaResult::Ok);
    assert(session.commit(4200)==OtaResult::Ok);
    assert(!session.rebootDue(4949) && session.rebootDue(4950) && Sink::committed==1);
    session.cancel();
    assert(session.restarting());
    puts("PASS: bounds, offset, disconnect, timeout, both headers, SHA failure, final-block cancel and explicit commit");
}
