/*
 * =====================================================================================
 *
 *       Filename:  util_inline.hpp
 *
 *    Description:  util_inline
 *
 *        Version:  1.0
 *        Created:  2024年07月31日 09时56分39秒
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

#ifndef UTIL_INLINE_INC
#define UTIL_INLINE_INC
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <atomic>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "ControlPack/Beam.hpp"
#include "E2L/E2LType.hpp"
#include "E2LScript/ExternClazz.hpp"
#include "FeedPack/Container.hpp"
#include "MessagePack/RingLoop.hpp"
#include "Toolkit/Norm.hpp"
#include "Toolkit/Util.hpp"
#include "Toolkit/UtilTime.hpp"
#include "Toolkit/eLog.hpp"
#include "assembler/BaseType.hpp"
#include "libs/DB/pg.hpp"
#include "libs/kafka/producer.hpp"
#include "libs/kafka/protocol/nbo.hpp"
#include "libs/kafka/protocol/proto.hpp"

namespace e2q {

struct __AutoInc_t {
    void init(std::thread::id _id, std::size_t num)
    {
        BasicLock _lock(_EMute);
        if (_autoinc.count(_id) == 0) {
            std::shared_ptr<e2q::AutoIncrement> ai =
                std::make_shared<e2q::AutoIncrement>();
            ai->init();
            ai->_number = num;
            _autoinc.insert({_id, ai});
        }
    }

    void AutoInit(std::thread::id _id, std::size_t num)
    {
        if (_autoinc.count(_id) == 1) {
            _autoinc.at(_id)->init();
            _autoinc.at(_id)->_number = num;
        }
        // else {
        //     elog::info("bad thread id:", _id);
        // }
    }
    void runs(std::thread::id _id) { _autoinc.at(_id)->_run_number += 1; }
    e2::Int_e Id(std::thread::id _id)
    {
        if (_autoinc.count(_id) == 1) {
            return _autoinc.at(_id)->Id();
        }

        elog::info("bad thread id:", _id);
        return 0;
    }
    e2::Int_e StoreId(std::thread::id _id)
    {
        if (_autoinc.count(_id) == 1) {
            return _autoinc.at(_id)->StoreId();
        }
        elog::info("bad thread id:", _id);
        return 0;
    }

    std::size_t number(std::thread::id _id)
    {
        if (_autoinc.count(_id) == 1) {
            return _autoinc.at(_id)->_number;
        }
        elog::info("bad thread id:", _id);
        return 0;
    }
    void dump()
    {
        for (auto it : _autoinc) {
            elog::echo(it.first, " it:", it.second->_number);
        }
    }

private:
    std::map<std::thread::id, std::shared_ptr<AutoIncrement>> _autoinc;
    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;

}; /* ----------  end of struct __AutoInc_t  ---------- */

typedef struct __AutoInc_t AutoInc_t;

inline AutoInc_t e2l_thread_map;

#define AutoInc(_id, num)                         \
    ({                                            \
        do {                                      \
            if (e2q::FixPtr != nullptr) {         \
                _id = std::this_thread::get_id(); \
            }                                     \
            else {                                \
                _id = e2q::global_id_class[2];    \
            }                                     \
            e2q::e2l_thread_map.init(_id, num);   \
        } while (0);                              \
    })

/**
 *  e2l variable store
 *   thread_id: { store id, store value }
 */

struct __Silk_t {
    void init(std::thread::id _id)
    {
        // BasicLock _lock(_EMute);
        std::map<e2::Int_e, e2::Int_e> p;
        _silk.insert({_id, p});
    }
    bool exist(std::thread::id _id) { return _silk.count(_id) == 0; }
    bool check(std::thread::id _id, e2::Int_e id)
    {
        return _silk.at(_id).count(id) == 0;
    }
    void insert(std::thread::id _id, e2::Int_e id, e2::Int_e val)
    {
        //  BasicLock _lock(_EMute);
        if (_silk.count(_id) == 1) {
            _silk[_id].insert({id, val});
        }
        else {
            llog::bug(" _id");
        }
    }
    void update(std::thread::id _id, e2::Int_e id, e2::Int_e val)
    {
        // BasicLock _lock(_EMute);
        if (_silk.count(_id) == 0 || _silk.at(_id).count(id) == 0) {
            return;
        }

        _silk[_id][id] = val;
    }
    e2::Int_e get(std::thread::id _id, e2::Int_e id)
    {
        if (_silk.count(_id) == 0) {
            llog::echo("id not found:", _silk.size(), " id:", id);
            return 0;
        }
        if (_silk.at(_id).count(id) == 0) {
            llog::echo("id not found:", id);
            return 0;
        }
        return _silk[_id][id];
    }

private:
    SharedMap<std::thread::id, std::map<e2::Int_e, e2::Int_e>> _silk;
    // using EMute = BasicLock::mutex_type;
    // mutable EMute _EMute;

}; /* ----------  end of struct __Silk_t  ---------- */

typedef struct __Silk_t Silk_t;
inline Silk_t e2l_silk;

#define E2LSILK(_bool, _id, id)                   \
    ({                                            \
        do {                                      \
            if (e2q::FixPtr != nullptr) {         \
                _id = std::this_thread::get_id(); \
            }                                     \
            else {                                \
                _id = e2q::global_id_class[2];    \
            }                                     \
            if (e2q::e2l_silk.exist(_id)) {       \
                e2q::e2l_silk.init(_id);          \
            }                                     \
            if (e2q::e2l_silk.check(_id, id)) {   \
                _bool = e2::Bool::B_FALSE;        \
            }                                     \
            else {                                \
                _bool = e2::Bool::B_TRUE;         \
            }                                     \
        } while (0);                              \
    })

struct __BarOHLC_t {
    void init(std::thread::id _id)
    {
        if (_bar_ohlc.count(_id) == 0) {
            BasicLock _lock(_EMute);
            __ohlc_t ohlc_val;
            _bar_ohlc.insert({_id, ohlc_val});
        }
    }

    std::size_t size(std::thread::id _id)
    {
        if (_bar_ohlc.count(_id) == 0) {
            elog::bug("bad thread id");
            return 0;
        }
        return _bar_ohlc.at(_id).ohlc.size();
    }

    e2::Int_e value(std::thread::id _id, e2::BarType bt)
    {
        if (_bar_ohlc.count(_id) == 0) {
            return 0;
        }
        e2::Int_e r = _bar_ohlc.at(_id).ohlc[bt];

        return r;
    }

    e2::Int_e HighPrice(std::size_t stock, std::size_t timeframe,
                        std::size_t bt, e2::Int_e count, e2::Int_e start)
    {
        int isread = 0;
        e2::Int_e ret = 0;
        std::array<e2q::SeqType, ohlc_column> ohlc;
        if (e2q::e2l_cnt != nullptr) {
            e2::Int_e next = count + start;
            for (e2::Int_e shift = start; shift < next; shift++) {
                isread =
                    e2q::e2l_cnt->data_ptr->read(ohlc, stock, timeframe, shift);

                if (isread != -1) {
                    e2::Int_e high = ret > ohlc[bt] ? ret : ohlc[bt];
                    ret = high;
                }
            }
        }
        return ret;
    }

    e2::Int_e row(std::size_t _id, e2::Int_e timeframe)
    {
        e2::Int_e ret = 0;
        if (e2q::e2l_cnt != nullptr) {
            ret = e2q::e2l_cnt->data_ptr->rows(_id, timeframe);
        }

        return ret;
    }

    e2::Int_e idx(std::size_t stock, std::size_t timeframe)
    {
        e2::Int_e ret = 0;
        if (e2q::e2l_cnt != nullptr) {
            ret = e2q::e2l_cnt->data_ptr->idx(stock, timeframe);
        }
        return ret;
    }

    e2::Bool update(std::thread::id _id, size_t stock, e2::TimeFrames timeframe,
                    std::size_t shift)
    {
        e2::Bool _bool = e2::Bool::B_FALSE;

        if (_bar_ohlc.count(_id) == 0 || e2q::e2l_cnt == nullptr) {
            elog::bug("e2l_cnt is null");
            return _bool;
        }

        // __ohlc_t ohlc = _bar_ohlc.at(_id);
        // if (idx == ohlc.idx && ohlc.shift == shift && ohlc.tf == timeframe) {
        //     return e2::Bool::B_TRUE;
        // }

        BasicLock _lock(_EMute);
        clear(_id);
        e2::Int_e ret = e2q::e2l_cnt->data_ptr->read(_bar_ohlc.at(_id).ohlc,
                                                     stock, timeframe, shift);

        if (shift == 1 && stock > 0) {
            std::size_t ctime = _bar_ohlc.at(_id).script_timestamp;
            std::size_t now_tt = e2q::e2l_cnt->data_ptr->now();

            // 当前一个周期的时间

            std::size_t now_ohlc_t = _bar_ohlc.at(_id).ohlc[OHLC_T::ohlc_t];
            // 转成秒数
            std::uint32_t time_sec = timeframe * 60 * DEF_NSEC;
            int frame = 0;
            if (now_tt > now_ohlc_t) {
                frame = int((now_tt - ctime) / time_sec);
                if (frame > 0) {
                    frame -= 1;
                }
            }
            else {
                frame = int((now_ohlc_t - ctime) / time_sec);
            }

            if (frame > 0) {
                shift += frame;
                ret = e2q::e2l_cnt->data_ptr->read(_bar_ohlc.at(_id).ohlc,
                                                   stock, timeframe, shift);
            }
#ifdef DEBUG
            UtilTime ut;
            std::size_t otime = _bar_ohlc.at(_id).ohlc[OHLC_T::ohlc_t];
            llog::echo("ohlc 5m frame time:", ut.toDate(otime),
                       " ohlc close:", _bar_ohlc.at(_id).ohlc[OHLC_T::close_t],
                       //  " idx0:", idxs[0], " idx1:", idxs[1],
                       " time frame:", timeframe, " stock:", stock,
                       " shift:", shift, " ret:", ret, " frame:", frame,
                       " now_ohlc_t:", now_ohlc_t, " now_tt:", now_tt,
                       " script:", _bar_ohlc.at(_id).script_timestamp);
#endif
        }

        if (ret < 0) {
            //  llog::bug("error ret :", ret);
            return _bool;
        }

        _bar_ohlc.at(_id).stock = stock;
        _bar_ohlc.at(_id).tf = timeframe;
        _bar_ohlc.at(_id).shift = shift;

        return e2::Bool::B_TRUE;
    }
    void now_timestamp(std::thread::id id, std::size_t now)
    {
        if (_bar_ohlc.count(id) == 0 || e2q::e2l_cnt == nullptr) {
            elog::bug("e2l_cnt is null");
            return;
        }
        _bar_ohlc.at(id).script_timestamp = now;
        // if (_bar_ohlc.at(id).start_timestamp == 0) {
        //   _bar_ohlc.at(id).start_timestamp = now;
        //}
        // _bar_ohlc.at(id).work_timestamp = now;
        // std::size_t frame = (_bar_ohlc.at(id).work_timestamp -
        //                      _bar_ohlc.at(id).start_timestamp) /
        //                     300;
        // llog::echo("frame:", frame);
    }

private:
    void clear(std::thread::id _id)
    {
        for (std::size_t m = 0; m < ohlc_column; m++) {
            _bar_ohlc.at(_id).ohlc[m] = 0;
        }
    }

    struct __ohlc_t {
        // 当前一笔报价的时间
        std::size_t script_timestamp = 0;

        std::size_t stock = 0;
        std::array<e2q::SeqType, ohlc_column> ohlc{0};
        std::size_t shift = 0;
        e2::TimeFrames tf;
    }; /* ----------  end of struct __ohlc_t  ---------- */
    // std::array<std::size_t, 3> idxs{0};

    std::map<std::thread::id, __ohlc_t> _bar_ohlc;

    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;

}; /* ----------  end of struct __BarOHLC_t  ---------- */

typedef struct __BarOHLC_t BarOHLC_t;

inline BarOHLC_t e2l_bar_ohlc;

#define E2LBAR(id)                           \
    ({                                       \
        do {                                 \
            id = std::this_thread::get_id(); \
            e2q::e2l_bar_ohlc.init(id);      \
        } while (0);                         \
    })

struct __OrderStruct {
    e2::Int_e id;  // tick or pos
    e2::SelectFlag select;
    e2::SelectFlag pool;
}; /* ----------  end of struct __OrderStruct  ---------- */

typedef struct __OrderStruct OrderStruct;

struct __Select_t {
    void insert(std::thread::id _id, e2::Int_e index, e2::SelectFlag select,
                e2::SelectFlag pool)
    {
        BasicLock _lock(_EMute);

        if (_os.count(_id) == 0) {
            e2q::OrderStruct os;
            os.id = index;
            os.select = select;
            os.pool = pool;
            _os.insert({_id, os});
        }
        else {
            _os.at(_id).id = index;
            _os.at(_id).select = select;
            _os.at(_id).pool = pool;
        }
    }

    bool check(std::thread::id _id) { return _os.count(_id) == 0; }
    e2q::OrderStruct get(std::thread::id _id) { return _os.at(_id); }

    void release(std::thread::id _id)
    {
        if (_os.count(_id) == 0) {
            elog::bug("bad thread id");
            return;
        }
        BasicLock _lock(_EMute);

        _os.at(_id).id = -1;
    }

private:
    std::map<std::thread::id, OrderStruct> _os;

    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;

}; /* ----------  end of struct __Select_t  ---------- */

typedef struct __Select_t Select_t;

inline Select_t e2_os;

struct __e2lAnalse {
    e2::Int_e id = 0;       // indicator id
    e2::Int_e quantId = 0;  // quant id
    std::string name = "";  // indicator name
    std::size_t etime = 0;  // index time
    std::string argv;       // indicator args
    std::string values;     // indicator value
    std::size_t init = 0;   // init
    std::string toString()
    {
        /**
         *  id,etime,name,argv,values
         */
        const char* fmt = "02%d,%d,%d,%s,%s,%s,%d";

        std::string ret = elog::format(fmt, id, etime, quantId, name.c_str(),
                                       argv.c_str(), values.c_str(), getpid());
        return ret;
    }
}; /* ----------  end of struct __e2lAnalse  ---------- */

typedef struct __e2lAnalse e2lAnalse;

struct __Analse_t {
    std::size_t size(std::thread::id _id) { return 0; }
    bool check(std::thread::id _id, e2::Int_e id)
    {
        return _analse.count(_id) > 0 && _analse.at(_id).count(id) == 1;
    }

    void init(std::thread::id _id)
    {
        BasicLock _lock(_EMute);
        std::map<e2::Int_e, e2lAnalse> val;
        _analse.insert({_id, val});
    }

    void update(std::thread::id _id, e2lAnalse ana)
    {
        BasicLock _lock(_EMute);

        if (_analse.count(_id) == 0) {
            std::map<e2::Int_e, e2lAnalse> val;
            val.insert({ana.id, ana});
            _analse.insert({_id, val});
        }
        else {
            if (_analse[_id].count(ana.id) == 0) {
                _analse[_id].insert({ana.id, ana});
            }
            else {
                _analse[_id][ana.id] = ana;
            }
        }
    }

    void addArgv(std::thread::id _id, e2::Int_e id, std::string args)
    {
        BasicLock _lock(_EMute);
        e2lAnalse ana;
        if (_analse.count(_id) == 0 || _analse[_id].count(id) == 0) {
            elog::bug(" e2_analse is empty:");
        }
        else {
            if (_analse.at(_id).at(id).init ==
                e2q::ticket_now.load(std::memory_order_acquire)) {
                if (_analse[_id][id].argv.length() == 0) {
                    _analse[_id][id].argv = args;
                }
                else {
                    _analse[_id][id].argv += "/" + args;
                }
            }
        }
    }
    void addValue(std::thread::id _id, e2::Int_e id, std::string args)
    {
        BasicLock _lock(_EMute);
        e2lAnalse ana;
        if (_analse.count(_id) == 0 || _analse[_id].count(id) == 0) {
            elog::bug(" e2_analse is empty:");
        }
        else {
            if (_analse.at(_id).at(id).etime ==
                e2q::ticket_now.load(std::memory_order_acquire)) {
                if (_analse[_id][id].values.length() == 0) {
                    _analse[_id][id].values = args;
                }
                else {
                    _analse[_id][id].values += "/" + args;
                }
            }
        }
    }

    /*
     * 多线程的时候，会有时候，保存不了的
     */
    void Save(std::thread::id _id)
    {
        e2q::UtilTime ut;
        if (_analse.count(_id) == 0) {
            elog::bug("bad thread id");
            return;
        }
        std::size_t now = ut.time();

        std::size_t number = e2q::e2l_thread_map.number(_id);

        double total_cash = 0;
        float postion = 0;

        if (e2q::FixPtr->_cash._thread_pos.count(number) == 0) {
            total_cash = e2q::FixPtr->_cash.TotalCash(number);
        }
        else {
            total_cash = e2q::FixPtr->_cash._thread_pos[number]._total_cash;
            postion = e2q::FixPtr->_cash._thread_pos[number]._postion;
        }

        std::size_t idx = e2q::GlobalDBPtr->getId();
        e2q::Pgsql* gsql = e2q::GlobalDBPtr->ptr(idx);
        if (gsql == nullptr) {
            elog::bug("analse not enough pg idx!");
            e2q::GlobalDBPtr->release(idx);
            return;
        }
        if (_analse.at(_id).size() == 0) {
            elog::info("analse is empty");
        }

        for (auto ana : _analse.at(_id)) {
            auto it = ana.second;
            gsql->insert_table("analse");
            gsql->insert_field("aid", it.id);
            gsql->insert_field("quantid", it.quantId);
            gsql->insert_field("name", it.name.c_str());
            gsql->insert_field("argv", it.argv.c_str());
            gsql->insert_field("postion", postion);
            gsql->insert_field("init_cash", total_cash);
            gsql->insert_field("ctime", now);

            gsql->insert_query(
                "verid",
                "( SELECT id FROM trade_info WHERE active = 1 ORDER "
                " BY ctime LIMIT 1) ");
            InsertCommit(gsql);
            int count = gsql->command_count();
            if (count <= 0) {
                elog::bug("analse insert command count == 0!!!");
            }
        }
        e2q::GlobalDBPtr->release(idx);
        _not = true;
    }

    bool isInit() { return _not; }

private:
    std::map<std::thread::id, std::map<e2::Int_e, e2lAnalse>> _analse;
    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;

    bool _not = false;

}; /* ----------  end of struct __Analse_t  ---------- */

typedef struct __Analse_t Analse_t;
inline Analse_t e2_analse;

struct __ProcessShare_t : public RingLoop {
    void add_proce(e2::Int_e id)
    {
        std::thread::id _id = std::this_thread::get_id();

        if (!check(id)) {
            _share_array.insert({id, _id});
        }
        else {
            _share_array[id] = _id;
        }
    }

    e2::Int_e length(e2::Int_e id)
    {
        std::thread::id _id;
        if (check(id)) {
            _id = _share_array.at(id);
        }
        else {
            _id = std::this_thread::get_id();
        }

        return RingLoop::length(_id, id);
    }

    e2::Int_e size(e2::Int_e id)
    {
        std::thread::id _id;
        if (check(id)) {
            _id = _share_array.at(id);
        }
        else {
            _id = std::this_thread::get_id();
        }

        return RingLoop::size(_id, id);
    }

    e2::Int_e get(e2::Int_e id, std::size_t idx)
    {
        std::thread::id _id;
        if (check(id)) {
            _id = _share_array.at(id);
        }
        else {
            _id = std::this_thread::get_id();
        }

        return RingLoop::get(_id, id, idx);
    }

private:
    bool check(e2::Int_e id) { return _share_array.count(id) == 1; }

    // 跨进程的
    // store id > thread_id
    SharedMap<e2::Int_e, std::thread::id> _share_array;

}; /* ----------  end of struct __ProcessShare_t  ---------- */

typedef struct __ProcessShare_t ProcessShare_t;
inline ProcessShare_t e2_share_array;

/**
 * exdi
 *
 */
// inline std::size_t exdiv_symbol;

typedef ExRD exdi_type;
// inline

struct __ExdiType {
#define ExData(sym, type, ret)                            \
    ({                                                    \
        do {                                              \
            if (_exdiv_map.count(sym) == 0) {             \
                ret = 0;                                  \
            }                                             \
            else {                                        \
                exdi_type et = _exdiv_map.at(sym).back(); \
                switch (type) {                           \
                    case 0:                               \
                        ret = et._cash;                   \
                        break;                            \
                    case 1:                               \
                        ret = et._share;                  \
                        break;                            \
                    case 2:                               \
                        ret = et._split;                  \
                        break;                            \
                    default:                              \
                        break;                            \
                }                                         \
            }                                             \
        } while (0);                                      \
    })

    void add(e2::Int_e sym, exdi_type et)
    {
        BasicLock _lock(_EMute);
        if (_exdiv_map.count(sym) == 0) {
            std::vector<exdi_type> etlist;
            etlist.push_back(et);
            _exdiv_map.insert({sym, etlist});
        }
        else {
            _exdiv_map.at(sym).push_back(et);
        }
    }

    e2::Int_e cash(e2::Int_e sym)
    {
        e2::Int_e ret = 0;
        ExData(sym, 0, ret);

        return ret;
    }

    e2::Int_e share(e2::Int_e sym)
    {
        e2::Int_e ret = 0;
        ExData(sym, 1, ret);

        return ret;
    }

    e2::Int_e split(e2::Int_e sym)
    {
        e2::Int_e ret = 0;
        ExData(sym, 2, ret);

        return ret;
    }

    e2::Bool date(e2::Int_e sym)
    {
        e2::Bool _bool = e2::Bool::B_FALSE;
        const char fmt[] = "%Y%m%d";
        UtilTime ut;
        std::string ymd = "";

        if (_exdiv_map.count(sym) > 0) {
            e2::Int_e eymd = _exdiv_map.at(sym).back()._ymd;

            ymd =
                ut.stamptostr(ticket_now.load(std::memory_order_acquire), fmt);
            e2::Int_e iymd = parse_int64(ymd.c_str());

            if (eymd == iymd) {
                _bool = e2::Bool::B_TRUE;
            }
        }

        return _bool;
    }
    void addPrice(e2::Int_e cfi, e2::Int_e price)
    {
        BasicLock _lock(_EMute);

        if (_exdi_price.count(cfi) == 0) {
            _exdi_price.insert({cfi, price});
        }
        else {
            _exdi_price[cfi] = price;
        }
    }

    e2::Int_e getPrice(e2::Int_e cfi)
    {
        e2::Int_e ret = 0;
        if (_exdi_price.count(cfi) == 1) {
            ret = _exdi_price.at(cfi);
        }
        if (ret <= 0) {
            elog::bug("cfi is bad:", cfi);
        }

        return ret;
    }

private:
    //  symid, price
    SharedMap<e2::Int_e, e2::Int_e> _exdi_price;
    SharedMap<e2::Int_e, std::vector<exdi_type>> _exdiv_map;

    //  std::size_t _idx = 0;
    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;
}; /* ----------  end of struct __ExdiType  ---------- */

typedef struct __ExdiType ExdiType;

inline ExdiType ExdiSymList;

// 二进制记录日是志

struct LogProto_t : public ProducerBase {
    void data(char* ptr)
    {
        idx = 0;
        _ptr = ptr;
        *(_ptr + idx) = e2l_pro_t::LOG;
        idx++;
    };
    void logtype(LogType_t lt)
    {
        *(_ptr + idx) = lt;
        idx++;
    }
    void numtype(NumberType_t nt)
    {
        *(_ptr + idx) = nt;
        idx++;
    }
    void value(std::uint64_t val)
    {
        idx += serialize_uint_t((_ptr + idx), val);
    }
    void deci(std::uint16_t d) { idx += serialize_uint_t((_ptr + idx), d); }
    void loc(std::uint32_t l)
    {
        idx += serialize_uint_t((_ptr + idx), l);

        std::uint64_t now =
            (std::uint64_t)e2q::ticket_now.load(std::memory_order_acquire);
        idx += serialize_uint_t((_ptr + idx), now);
        std::uint32_t pid = (std::uint32_t)getpid();
        idx += serialize_uint_t((_ptr + idx), pid);
    }
    void vname(const char* vname)
    {
        if (vname == nullptr) {
            elog::bug("vname is nullptr");
            return;
        }
        int n = snprintf(NULL, 0, "%s", vname);
        if (n < 1) {
            elog::bug(elog::format("error vname:%s\n", vname));
            return;
        }
        std::uint16_t vname_size = (std::uint16_t)n;
        if (vname_size > max_vname) {
            vname_size = max_vname;
        }
        idx += serialize_uint_t((_ptr + idx), vname_size);
        memcpy((_ptr + idx), vname, vname_size);
        idx += (std::size_t)vname_size;
    }
    void path(const char* p)
    {
        int n = snprintf(NULL, 0, "%s", p);
        if (n <= 1) {
            elog::bug(elog::format("error path:%s\n", p));

            return;
        }
        std::uint16_t path_size = (std::uint16_t)n;
        if (path_size > max_path) {
            path_size = max_path;
        }
        idx += serialize_uint_t((_ptr + idx), path_size);
        memcpy((_ptr + idx), p, path_size);
        idx += (std::size_t)path_size;
    }
    std::size_t size() { return idx; }

private:
    std::size_t idx = 0;
    char* _ptr;
    std::uint16_t max_vname = 50;
    std::uint16_t max_path = 205;
}; /* ----------  end of struct LogProto_t  ---------- */

typedef struct LogProto_t LogProto_t;

struct LogProtoBin_t {
    void init(std::thread::id tid)
    {
        if (_ldata.count(tid) == 1) {
            return;
        }
        BasicLock _lock(_EMute);

        file_info_type pfile;
        // FILE* pFile;
        std::size_t idh = _idx++;
        auto dirIter = std::filesystem::directory_iterator(_dir);

        for (auto& entry : dirIter) {
            if (entry.is_regular_file()) {
                ++idh;
            }
        }

        std::string lpath = "";
        if (e2q::FixPtr != nullptr) {
            lpath = _dir + elog::format("%d_%ld_.log", getpid(), idh);
        }
        else {
            lpath = _dir + elog::format("oms_%d_%ld_.log", getpid(), idh);
        }

        pfile._fd = SafeFileCheck(lpath.c_str(), 0644);
        if (pfile._fd == -1) {
            return;
        }
        pfile._file = fdopen(pfile._fd, "wb");
        if (pfile._file == NULL) {
            close(pfile._fd);
            elog::bug("open log file error");
            return;
        }
        pfile._isFlush = 0;
        _ldata.insert({tid, pfile});
    }
    void release()
    {
        for (auto it : _ldata) {
            if (it.second._file != NULL) {
                fflush(it.second._file);
                fclose(it.second._file);
                close(it.second._fd);
            }
        }
    }
    void data(const char* p, std::size_t len, std::thread::id tid)
    {
        if (p == nullptr || len <= 0 || _ldata.count(tid) == 0) {
            elog::bug("data tid");
            return;
        }

        BasicLock _lock(_EMute);

        FILE* pFile = _ldata.at(tid)._file;
        std::size_t isflush = _ldata.at(tid)._isFlush;
        std::size_t size_l = fwrite(p, sizeof(char), len, pFile);
        if (size_l != (len)) {
            elog::echo("size_l:", size_l, " len:", len);
        }
        fputc('\0', pFile);

        e2q::UtilTime ut;
        std::size_t now = ut.time();
        if (isflush == 0) {
            _ldata.at(tid)._isFlush = now;
            return;
        }
        if ((now - isflush) < _next_time) {
            return;
        }
        _ldata.at(tid)._isFlush = now;

        fflush(pFile);
    }
    void dir(std::string& dir) { _dir = "./" + dir + "/"; }

private:
    struct __file_info {
        int _fd;
        FILE* _file;
        std::size_t _isFlush = 0;
    }; /* ----------  end of struct __file_info  ---------- */

    typedef struct __file_info file_info_type;
    std::map<std::thread::id, file_info_type> _ldata;

    std::size_t _idx = 0;

    std::size_t _next_time = 100;
    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;

    // 以后再自定义吧
    std::string _dir = GlobalMainArguments.log_dir;
}; /* ----------  end of struct LogProtoBin_t  ---------- */

typedef struct LogProtoBin_t LogProtoBin_t;

#ifdef KAFKALOG
struct LogProtoPtr_t : public Producer {
#else
struct LogProtoPtr_t : public LogProtoBin_t {
#endif
    void log(std::thread::id tid, char** ptr)
    {
        BasicLock _lock(_EMute);
        std::hash<std::thread::id> hasher;
        std::size_t idh = hasher(tid);

        if (_data.count(idh) == 0) {
            log_struct aval;
            aval.ldata = (char*)calloc(elm_size, sizeof(char*));
            aval.count = 0;
            aval.debug = e2::Bool::B_TRUE;
            _data.insert({idh, aval});
        }

        _data.at(idh).count += 1;
        *ptr = _data.at(idh).ldata;
        memset(*ptr, '\0', elm_size);
    }
    void Debug(std::thread::id tid, e2::Bool b)
    {
        BasicLock _lock(_EMute);
        std::hash<std::thread::id> hasher;
        std::size_t idh = hasher(tid);
        if (_data.count(idh) == 0) {
            log_struct aval;
            aval.ldata = (char*)calloc(elm_size, sizeof(char*));
            aval.count = 0;
            aval.debug = b;
            _data.insert({idh, aval});
        }

        _data.at(idh).debug = b;
    }
    e2::Bool isDebug(std::thread::id tid)
    {
        std::hash<std::thread::id> hasher;
        std::size_t idh = hasher(tid);
        if (_data.count(idh) == 0) {
            return e2::Bool::B_TRUE;
        }
        return _data.at(idh).debug;
    }
    std::size_t len() { return elm_size; }
    void exist()
    {
        for (auto it : _data) {
            if (it.second.ldata != nullptr) {
                free(it.second.ldata);
                it.second.ldata = nullptr;
                // elog::info("use size:", it.second.count);
            }
        }
#ifdef KAFKALOG
        Producer::exist();
#else
        LogProtoBin_t::release();
#endif
    }

private:
    std::size_t elm_size = fldsiz(E2LScriptLogMessage, MsgType) +
                           fldsiz(E2LScriptLogMessage, logt) +
                           fldsiz(E2LScriptLogMessage, value) +
                           fldsiz(E2LScriptLogMessage, loc) +
                           fldsiz(E2LScriptLogMessage, ticket_now) +
                           fldsiz(E2LScriptLogMessage, pid) +
                           fldsiz(E2LScriptLogMessage, vname_len) +
                           fldsiz(E2LScriptLogMessage, path_len) +
                           fldsiz(E2LScriptLogMessage, alpha);

    struct __log_struct {
        char* ldata;
        std::size_t count;
        e2::Bool debug;
    }; /* ----------  end of struct __log_struct  ---------- */

    typedef struct __log_struct log_struct;
    // hash thread id ->
    std::map<std::size_t, log_struct> _data;
    using EMute = BasicLock::mutex_type;
    mutable EMute _EMute;
}; /* ----------  end of struct LogProtoPtr_t  ---------- */

typedef struct LogProtoPtr_t LogProtoPtr_t;

inline LogProtoPtr_t log;

#ifdef KAFKALOG

#define E2LOG(dptr, dsize, tid)                             \
    ({                                                      \
        do {                                                \
            if (e2q::FinFabr != nullptr &&                  \
                e2q::FinFabr->_source.length() > 0) {       \
                e2q::log.data(dptr, dsize, lp.header(tid)); \
            }                                               \
            else if (e2q::FixPtr != nullptr &&              \
                     e2q::FixPtr->_source.length() > 0) {   \
                e2q::log.data(dptr, dsize, lp.header(tid)); \
            }                                               \
            else {                                          \
                std::hash<std::thread::id> hasher;          \
                std::size_t idh = hasher(tid);              \
                fprintf(stderr, "%s, %ld\n", dptr, idh);    \
            }                                               \
        } while (0);                                        \
    })

#else

#define E2LOG(dptr, dsize, tid)              \
    ({                                       \
        do {                                 \
            e2q::log.data(dptr, dsize, tid); \
        } while (0);                         \
    })
#endif

struct PSF_t : public ProducerBase {
    void data(char* ptr)
    {
        idx = 0;
        _ptr = ptr;
        *(_ptr + idx) = e2l_pro_t::PROCESS;
        idx++;
    };
    void kind(ProcessStatusKind k)
    {
        std::uint16_t k16 = (std::uint16_t)k;
        idx += serialize_uint_t((_ptr + idx), k16);
    };
    void index(std::uint32_t l) { idx += serialize_uint_t((_ptr + idx), l); };

private:
    std::size_t idx = 0;
    char* _ptr;
}; /* ----------  end of struct PSF_t  ---------- */

typedef struct PSF_t PSF_t;
/*
 * ================================
 *        Class:  ProcessStatusCon
 *  Description:  e2q 进程的信号
 * ================================
 */
class ProcessStatusCon : public ConnectBeamClass<ConnectSignal> {
public:
    /* =============  LIFECYCLE     =================== */
    ProcessStatusCon() {}; /* constructor */

    /* =============  ACCESSORS     =================== */
    /* =============  MUTATORS      =================== */
    void resource() {}
    void callback(std::shared_ptr<e2q::ConnectSignal> beam)
    {
        if (beam == nullptr || beam->id != SigId::_process_status) {
            return;
        }
        // elog::echo("connect");
        _beam = std::move(beam);
    }

    void status(PushProcessStatus k) { _beam->stash(_con_fun, k); };
    void status(ProcessStatusKind k)
    {
        PushProcessStatus pps;
        pps.pkind = k;
        pps.pindex = 0;
        _beam->stash(_con_fun, pps);
    };
    /* =============  OPERATORS     =================== */

protected:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */

private:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */
    std::shared_ptr<e2q::ConnectSignal> _beam;
    e2q::bridge::StashType<PushProcessStatus, PushProcessStatus> _con_fun =
        [](PushProcessStatus x) { return x; };
}; /* -----  end of class ProcessStatusCon  ----- */

inline std::shared_ptr<e2q::ProcessStatusCon> globle_psc = nullptr;

inline Producer globle_producer;
/*
 * ================================
 *        Class:  ProcessStatusFun
 *  Description:
 * ================================
 */
class ProcessStatusFun : public FuncBeamClass<FuncSignal> {
public:
    /* =============  LIFECYCLE     =================== */
    ProcessStatusFun() {}; /* constructor */
    /* =============  ACCESSORS     =================== */

    /* =============  MUTATORS      =================== */
    // void resource() {}

    void callback(std::shared_ptr<e2q::FuncSignal> beam)
    {
        if (beam == nullptr || beam->id != SigId::_process_status) {
            return;
        }
        // elog::echo("ProcessStatusFun");
        e2q::bridge::ReceiveType<PushProcessStatus> tfun =
            [this](PushProcessStatus p) {
                // elog::echo("ps fun p:", p);
                PSF_t psf_t;
                psf_t.data(_data);
                psf_t.kind(p.pkind);
                psf_t.index(p.pindex);
                globle_producer.data(_data, _psc_size, psf_t.header(_tid));
            };
        beam->receive(tfun);
    }
    bool run()
    {
        ret = FinFabr->_process_topic.length() > 0;
        if (ret) {
            _tid = std::this_thread::get_id();
            _data = (char*)calloc(_psc_size, sizeof(char*));

            globle_producer.init(FinFabr->_source, FinFabr->_process_topic);
        }

        return ret;
    }
    void stop()
    {
        if (ret) {
            // elog::echo("process status fun stop");
            if (_data != nullptr) {
                PSF_t psf_t;
                psf_t.data(_data);
                psf_t.kind(ProcessStatusKind::_OMS_STOP);
                psf_t.index(0);

                globle_producer.data(_data, _psc_size, psf_t.header(_tid));

                free(_data);
                _data = nullptr;
                globle_producer.exist();
            }
        }
    }
    /* =============  OPERATORS     =================== */

protected:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */

private:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */
    std::thread::id _tid;

    bool ret = false;

    std::size_t _psc_size =
        fldsiz(PushProcessStatus, MsgType) + fldsiz(PushProcessStatus, pkind) +
        fldsiz(PushProcessStatus, pindex) + fldsiz(PushProcessStatus, Aligned);

    char* _data = nullptr;
}; /* -----  end of class ProcessStatusFun  ----- */

}  // namespace e2q
#endif /* ----- #ifndef UTIL_INLINE_INC  ----- */
