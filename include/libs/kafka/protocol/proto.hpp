/*
 * =====================================================================================
 *
 *       Filename:  proto.hpp
 *
 *    Description:  proto
 *
 *        Version:  1.0
 *        Created:  2025/02/22 10时44分19秒
 *       Revision:  none
 *       Compiler:  gcc
 *
 *         Author:  vyouzhi (vz), vyouzhi@gmail.com
 *   Organization:  Etomc2.com
 *        LICENSE:  BSD-3-Clause license
 *
 *  Copyright (c) 2019-2022, vyouzhi
 *  All rights reserved.
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions are met:
 *  * Redistributions of source code must retain the above copyright
 *  notice, this list of conditions and the following disclaimer.
 *  * Redistributions in binary form must reproduce the above copyright
 *  notice, this list of conditions and the following disclaimer in the
 *  documentation and/or other materials provided with the distribution.
 *  * Neither the name of vyouzhi and/or the DataFrame nor the
 *  names of its contributors may be used to endorse or promote products
 *  derived from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL vyouzhi BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA,
 * OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * =====================================================================================
 */

#ifndef PROTO_INC
#define PROTO_INC

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Toolkit/Norm.hpp"
#include "libs/kafka/protocol/nbo.hpp"
namespace e2q {

enum e2l_pro_t {
    INIT = 'I',
    XDXR = 'X',
    RUN = 'R',
    SUSPEND = 'S',
    TICK = 'T',
    MARKETING = 'M',
    CUSTOM = 'C',
    EXIT = 'E',
    LOG = 'L',
    DEAL = 'D',
    PROCESS = 'P'
}; /* ----------  end of enum e2l_pro_t  ---------- */

typedef enum e2l_pro_t E2l_pro_t;

enum aligned_t {
    UNDER = 'U',  // 进行中
    PULL = 'P'    // 完成
}; /* ----------  end of enum aligned_t  ---------- */

typedef enum aligned_t Aligned_t;

struct BaseMessage {
    char MsgType;
    char Aligned;
}; /* ----------  end of struct BaseMessage  ---------- */

typedef struct AlignedMessage AlignedMessage;

#define E2QSTOCK_LENGTH 10

// index or symbol
enum InitType {
    INDEX = 'i',
    TRADE = 't'
}; /* ----------  end of enum InitType  ---------- */
typedef enum InitType InitType;

struct StockInfoMessage : public BaseMessage {
    char Stock[E2QSTOCK_LENGTH] = {0};
    std::uint32_t CfiCode = 0;
    std::uint64_t unix_time = 0;
}; /* ----------  end of struct StockInfoMessage  ---------- */

typedef struct StockInfoMessage StockInfoMessage;

/* -------
| Name         | Offset | Length | Value   | Notes|
| :----------- | ------ | ------ | ------- | ------------  |
| Message Type | 0      | 1      | 'I'     | Init Type     |
| stock        | 1      | 10     | Alpha   | 股票名称      |
| cficode      | 11     | 4      | Integer | cfi code      |
| type         | 15     | 1      | Alpha   | InitType      |
| TickTime     | 16     | 4      | Integer | 报价的间隔时间|
| unix_time    | 20     | 8      | Inte 64 | 默认为上市时间|
| Aligned      | 28     | 1      | Alpha   | Aligned_t     |


--------
*/
struct SystemInitMessage : public StockInfoMessage {
    char Itype = InitType::INDEX;
    std::uint32_t OfferTime = 0;

}; /* ----------  end of struct SystemInitMessage  ---------- */

typedef struct SystemInitMessage SystemInitMessage;

// 交易市场信息，新上市股票或退市

/*
 *
 | Name         | Offset | Length | Value   | Notes|
| :----------- | ------ | ------ | ------- | -------------- |
| Message Type | 0      | 1      | 'I'     | Init Type      |
| action       | 1      | 1      | Alpha   | DoIAction      |
| stock        | 2      | 10     | Alpha   | 股票名称       |
| cficode      | 12     | 4      | Integer | cfi code       |
| unix_time    | 16     | 8      | Inte 64 | 上市or退市时间 |
| Aligned      | 24     | 1      | Alpha   | Aligned_t      |

 */

struct MarketDelOrIPOMessage : public StockInfoMessage {
    std::uint16_t count_down;
    char action = DoIAction::LIST;

}; /* ----------  end of struct MarketDelOrIPOMessage  ---------- */

typedef struct MarketDelOrIPOMessage MarketDelOrIPOMessage;

/**
 * 分红 配股
 */

/* ----
| Name         | Offset | Length | Value   | Notes      |
| :----------- | ------ | ------ | ------- | ---------- |
| Message Type | 0      | 1      | 'X'     | 除权分红   |
| cficode      | 1      | 4      | Integer | cfi code   |
| year         | 5      | 2      | Integer | year       |
| month        | 7      | 2      | Integer | month      |
| day          | 9      | 2      | Integer | day        |
| category     | 11     | 2      | Integer | category   |
| fenhong      | 13     | 4      | Integer | fenhong    |
| songzhuangu  | 17     | 4      | Integer | songzhuangu|
| split        | 11     | 4      | Integer | split      |
| outstanding  | 25     | 4      | Integer | outstanding|
| outstandend  | 26     | 4      | Integer | outstandend|
| mrketCaping  | 33     | 4      | Integer | mrketCaping|
| Aligned      | 37     | 1      | Alpha   | aligned_t  |

*/
struct StockAXdxrMessage : public BaseMessage {
    std::uint32_t CfiCode = 0;
    std::uint16_t year = 0;
    std::uint16_t month = 0;
    std::uint16_t day = 0;
    std::uint16_t category = 0;
    std::uint32_t fenhong = 0;
    std::uint32_t songzhuangu = 0;
    std::uint32_t split = 0;
    std::uint32_t outstanding = 0;
    std::uint32_t outstandend = 0;
    std::uint32_t mrketCaping = 0;
    std::uint16_t uint = 0;  // 10 送，还是 100 送
}; /* ----------  end of struct StockAXdxrMessage  ---------- */

typedef struct StockAXdxrMessage StockAXdxrMessage;

/*--

| Name         | Offset | Length | Value   | Notes       |
| :----------- | ------ | ------ | --------- | --------- |
| Message Type | 0      | 1      | 'T'       | Tick      |
| cficode      | 1      | 4      | Integer   |  cfi code |
| unix_time    | 5      | 8      | Integer64 | unix_time |
| frame        | 13     | 2      | Integer16 | frame     |
| side         | 15     | 1      | Alpha     | 'B', 'S'  |
| price        | 16     | 6      | Integer64 | price     |
| qty          | 22     | 6      | Integer64 | qty       |
| number       | 28     | 6      | Integer32 | number    |
| match        | 34     | 1      | Alpha     | 'n','y'   |
| Aligned      | 35     | 1      | Alpha     | Aligned_t |

 */
// if qty == 0   // 涨跌停 不撮合交易
struct MarketTickMessage : public BaseMessage {
    std::uint32_t CfiCode = 0;
    std::uint64_t unix_time = 0;
    std::uint16_t frame = 0;
    char side = 'B';          // BID OR ASK  change e2::Side
    std::uint64_t price = 0;  // last price
    std::uint64_t qty = 0;
    std::uint32_t number = 0;
    char match = 'n';  // not match ticket, yes match ticket
                       // fixapplication matcher use this

    std::size_t mtmLen()
    {
        mlen = 1;
        mlen += sizeof(CfiCode);
        mlen += sizeof(unix_time);
        mlen += sizeof(frame);
        mlen++;  // side
        mlen += sizeof(price) - 2;
        mlen += sizeof(qty) - 2;
        mlen += sizeof(number);
        mlen += sizeof(match);

        return mlen;
    }
    /*
     * ===  FUNCTION  =============================
     *
     *         Name:  mtm
     *  ->  void *
     *  Parameters:
     *  - size_t  arg
     *  Description:
     *
     * ============================================
     */
    int mtm(const char* ptr)
    {
        std::size_t idx = 0;

        idx += parse_uint_t(ptr + idx, CfiCode);

        if (CfiCode > 0) {
            CfiCode += E2QCfiStart;
        }

        idx += parse_uint_t(ptr + idx, unix_time);

        idx += parse_uint_t(ptr + idx, frame);

        side = *(ptr + idx);
        idx++;

        idx += parse_uint_t<std::uint64_t, 2>(ptr + idx, price);
        idx += parse_uint_t<std::uint64_t, 2>(ptr + idx, qty);
        idx += parse_uint_t(ptr + idx, number);

        match = *(ptr + idx);
        idx++;

        Aligned = *(ptr + idx);
        return 0;
    } /* -----  end of function mtm  ----- */

private:
    std::size_t mlen = 1;  // aligned
}; /* ----------  end of struct MarketTickMessage  ---------- */

typedef struct MarketTickMessage MarketTickMessage;

/*--

| Name         | Offset | Length | Value     | Notes       |
| :----------- | ------ | ------ | --------- | --------- |
| Message Type | 0      | 1      | 'D'       | Deal      |
| stock        | 1      | 10     | Alpha     | 股票名称      |
| side         | 11     | 1      | Alpha     | 'B', 'S', 'C'  |
| dprice       | 12     | 6      | Integer64 | 成交均价     |
| dqty         | 18     | 6      | Integer64 | qty       |
| commission   | 24     | 6      | Integer64 | commission       |
| tamount      | 30     | 6      | Integer64 | 成交额   |
| tdate        | 36     | 6      | Integer32 | trade date       |
| ttime        | 42     | 6      | Integer32 | trade time       |
| unix_time    | 48     | 8      | Integer64 | unix_time |
| ticket       | 54     | 8      | Integer64 | 当前一笔的ticket |
| unique_size  | 62     | 6      | Integer16 | size   |
| unique_id    | 68     | 256    | Alpha     | unique value   |
| Aligned      | 324    | 1      | Alpha     | Aligned_t |

 */
/**
 * 单独的撮合价格, 外部 目前基本上是 qmt 在使用的
 */
struct DealMatchMessage : public BaseMessage {
    char stock[E2QSTOCK_LENGTH] = {0};
    char side = 'B';           // B buy  OR S sell   , C == cancel order
    std::uint64_t dprice = 0;  // last price
    std::uint64_t dqty = 0;
    std::uint64_t commission = 0;  // last price
    std::uint64_t tamount = 0;
    std::uint32_t tdate = 0;
    std::uint32_t ttime = 0;
    std::uint64_t unix_time = 0;
    std::uint64_t ticket = 0;
    std::uint16_t unique_size = 0;
    char unique_id[256] = {0};

    std::size_t mtmLen()
    {
        mlen = 1;
        std::size_t stock_len = sizeof(stock);
        mlen += stock_len;
        mlen += sizeof(side);
        mlen += sizeof(dprice) - 2;
        mlen += sizeof(dqty) - 2;
        mlen += sizeof(commission) - 2;
        mlen += sizeof(tamount) - 2;
        mlen += sizeof(tdate);
        mlen += sizeof(ttime);
        mlen += sizeof(unix_time);
        mlen += sizeof(ticket);
        mlen += sizeof(unique_size);
        return mlen;
    }
    /*
     * ===  FUNCTION  =============================
     *
     *         Name:  dmm
     *  ->  void *
     *  Parameters:
     *  - size_t  arg
     *  Description:
     *
     * ============================================
     */
    int dmm(const char* ptr)
    {
        std::size_t idx = 0;

        std::size_t stock_len = sizeof(stock);

        stock_len--;
        std::memcpy(stock, ptr + idx, stock_len);
        idx += stock_len;

        side = *(ptr + idx);
        idx++;

        idx += parse_uint_t<std::uint64_t, 2>(ptr + idx, dprice);
        idx += parse_uint_t<std::uint64_t, 2>(ptr + idx, dqty);
        idx += parse_uint_t<std::uint64_t, 2>(ptr + idx, commission);
        idx += parse_uint_t<std::uint64_t, 2>(ptr + idx, tamount);

        idx += parse_uint_t(ptr + idx, tdate);
        idx += parse_uint_t(ptr + idx, ttime);
        idx += parse_uint_t(ptr + idx, unix_time);
        idx += parse_uint_t(ptr + idx, ticket);

        idx += parse_uint_t(ptr + idx, unique_size);

        if (unique_size > 256) {
            unique_size = 256;
        }

        memcpy(unique_id, ptr + idx, unique_size);
        idx += unique_size;

        Aligned = *(ptr + idx);

        std::size_t len =
            snprintf(NULL, 0, "%llu", (unsigned long long)unix_time) + 1;

        if (len < 12) {
            unix_time *= 1000;
        }

        return 0;
    } /* -----  end of function dmm  ----- */
private:
    std::size_t mlen = 1;  // aligned

}; /* ----------  end of struct DealMatchMessage  ---------- */

typedef struct DealMatchMessage DealMatchMessage;

// symbol...
using deal_match_type = func_type<DealMatchMessage&>;

/**
 * 定义数据
 *
 */

enum CmType {
    UINT16 = '6',
    UINT32 = '2',
    UINT64 = '4'
}; /* ----------  end of enum CmType  ---------- */

typedef enum CmType CmType;

/*
| Name         | Offset | Length | Value     | Notes          |
| :----------- | ------ | ------ | --------- | -------------- |
| Message Type | 0      | 1      | 'C'       | Custom process |
| cficode      | 1      | 4      | Integer   |  cfi code      |
| index        | 5      | 2      | Integer16 | value deci     |
| size         | 7      | 2      | Integer16 | value deci     |
| type         | 9      | 1      | Alpha     |'n'Negative,'p'Positive, 符号位|
| sign         | 10     | 1      | Alpha     | data list      |
| value        | 11     | 2,4,8..| I16,32,64 | data list      |
| Aligned      |listsize| 1      | Alpha    RecordDealCommission | aligned_t |

*/

struct CustomMessage : public BaseMessage {
    std::uint32_t CfiCode = 0;
    std::uint16_t index = 0;  // 可以用作 dict 的索引
    std::uint16_t size = 0;
    char type;  // CmType
    std::size_t mtmLen()
    {
        mlen = 1;

        mlen += sizeof(CfiCode);
        mlen += sizeof(index);
        mlen += sizeof(size);
        mlen += sizeof(type);
        return mlen;
    }

private:
    std::size_t mlen = 1;  // aligned
}; /* ----------  end of struct CustomMessage  ---------- */

typedef struct CustomMessage CustomMessage;

#define GetMsgData(array_data, cfi, index, value_uint)                    \
    ({                                                                    \
        do {                                                              \
            for (std::size_t m = 0; m < cmsg.size; m++) {                 \
                char sign = *(ptr + idx);                                 \
                idx++;                                                    \
                idx += parse_uint_t(ptr + idx, value_uint);               \
                if (sign == 'n') {                                        \
                    value_uint = 0 - value_uint;                          \
                }                                                         \
                array_data.push_back(cfi, index, m, (SeqType)value_uint); \
                if (idx >= (std::size_t)sz) {                             \
                    break;                                                \
                }                                                         \
            }                                                             \
        } while (0);                                                      \
    })

struct __CustomMsgStore {
    void init(std::uint32_t cfi, std::uint16_t idx, std::size_t len)
    {
        BasicLock _lock(_CMute);
        if (len == 0 || len > _max_size) {
            len = _max_size;
        }
        if (_datas.count(cfi) == 0) {
            std::vector<SeqType> v(len);
            std::pair<std::uint32_t, std::vector<SeqType>> value =
                std::make_pair(0, v);
            std::map<std::uint16_t,
                     std::pair<std::uint32_t, std::vector<SeqType>>>
                vi;
            vi.insert({idx, value});
            _datas.insert({cfi, vi});
        }

        if (_datas[cfi].count(idx) == 0) {
            std::vector<SeqType> v(len);
            std::pair<std::uint32_t, std::vector<SeqType>> value =
                std::make_pair(0, v);
            _datas[cfi].insert({idx, value});
        }
        else {
            _datas[cfi][idx].first++;
        }
    }

    void push_back(std::uint32_t cfi, std::uint16_t idx, std::size_t pos,
                   SeqType data)
    {
        if (_datas.count(cfi) == 0) {
            printf("cfi:%lu \n", (unsigned long)cfi);

            return;
        }
        if (_datas[cfi].count(idx) == 0) {
            printf("idx:%lu \n", (unsigned long)idx);
            return;
        }
        std::size_t _pos = pos % _datas[cfi][idx].second.size();
        _datas[cfi][idx].second[_pos] = data;
    }

    // 记录当前是第N 组数据
    std::uint32_t number(std::uint32_t cfi, std::uint16_t idx)
    {
        if (_datas.count(cfi) == 0) {
            printf("cfi:%lu \n", (unsigned long)cfi);

            return 0;
        }
        if (_datas[cfi].count(idx) == 0) {
            printf("idx:%ld \n", (unsigned long)idx);
            return 0;
        }
        return _datas[cfi][idx].first;
    }

    // 单个组的数据有多少个值
    std::size_t size(std::uint32_t cfi, std::uint16_t idx)
    {
        if (_datas.count(cfi) == 0) {
            printf("cfi:%lu \n", (unsigned long)cfi);

            return 0;
        }
        if (_datas[cfi].count(idx) == 0) {
            printf("idx:%lu \n", (unsigned long)idx);
            return 0;
        }

        return _datas[cfi][idx].second.size();
    }

    SeqType get(std::uint32_t cfi, std::uint16_t idx, std::size_t pos)
    {
        if (_datas.count(cfi) == 0) {
            return 0;
        }
        if (_datas[cfi].count(idx) == 0) {
            return 0;
        }
        if (pos >= _datas[cfi][idx].second.size()) {
            return 0;
        }
        return _datas[cfi][idx].second[pos];
    }

private:
    // 不够好用，以后再优化吧
    // cfi ->  idx -> {index , value []}
    std::map<
        std::uint32_t,
        std::map<std::uint16_t, std::pair<std::uint32_t, std::vector<SeqType>>>>
        _datas;

    std::size_t _max_size = 32;
    using CMute = BasicLock::mutex_type;
    mutable CMute _CMute;
}; /* ----------  end of struct __CustomMsgStore  ---------- */

typedef struct __CustomMsgStore CustomMsgStore;

/**
 * log proto
 */
enum LogType_t {
    BASE = 'B',
    LINE = 'L',
    PRO = 'P',
    TIME = 'T'
}; /* ----------  end of enum LogType_t  ---------- */

typedef enum LogType_t LogType_t;

enum NumberType_t {
    NEGATIVE = 'N',  // -1121
    POSITIVE = 'P'   // 2323
}; /* ----------  end of enum NumberType_t  ---------- */

typedef enum NumberType_t NumberType_t;

#define DYNAMIC_ALPHA 256

struct E2LScriptLogMessage {
    char MsgType;
    char logt;
    char numt;
    std::uint64_t value;
    std::uint16_t deci = 0;
    std::uint32_t loc = 0;
    std::uint64_t ticket_now = 0;
    std::uint32_t pid = 0;
    std::uint16_t vname_len = 0;
    std::uint16_t path_len = 0;
    char alpha[DYNAMIC_ALPHA] = {0};
}; /* ----------  end of struct E2LScriptLogMessage  ---------- */

typedef struct E2LScriptLogMessage E2LScriptLogMessage;

/*
| Name         | Offset | Length | Value     | Notes          |
| :----------- | ------ | ------ | --------- | -------------- |
| Message Type | 0      | 1      | 'P'       | Process Status |
| kind         | 1      | 2      | Integer16 |  Status Kind   |
| index        | 3      | 2      | Integer32 | index          |
| Aligned      | 5      | 1      | Alpha     | aligned_t      |
*/

enum __ProcessStatusKind {
    _PRO_START = 0,
    _OMS_INIT,  // oms_init
    _EA_INIT,
    _EA_RUN,
    _EA_CHANGING,
    _EA_CHANGED,
    _OMS_MATCHER,
    _OMS_STOP,
    _PRO_STOP
}; /* ----------  end of enum __ProcessStatusKind  ---------- */

typedef enum __ProcessStatusKind ProcessStatusKind;

struct PushProcessStatus : public BaseMessage {
    ProcessStatusKind pkind;
    std::uint64_t pindex;

}; /* ----------  end of struct __PushProcessStatus  ---------- */

typedef struct PushProcessStatus PushProcessStatus;

}  // namespace e2q
#endif /* ----- #ifndef PROTO_INC  ----- */
