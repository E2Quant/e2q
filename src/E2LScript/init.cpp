/*
 * =====================================================================================
 *
 *       Filename:  init.cpp
 *
 *    Description:  init
 *
 *        Version:  1.0
 *        Created:  2024年01月27日 16时02分23秒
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
 * =====================================================================================
 */
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <string>
#include <thread>

#include "E2L/E2LType.hpp"
#include "E2LScript/ExternClazz.hpp"
#include "E2LScript/e2lLead.hpp"
#include "E2LScript/foreign.hpp"
#include "Toolkit/GlobalConfig.hpp"
#include "Toolkit/Util.hpp"
#include "Toolkit/UtilTime.hpp"
#include "assembler/BaseType.hpp"
#include "libs/bprinter/table_printer.h"
#include "utility/Log.hpp"
namespace e2l {

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  isInit
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  InitOk.I_Proc
 * ============================================
 */
e2::Int_e isInit()
{
    e2::Int_e ret = e2::InitOk::I_OK;
    if (e2q::FixPtr != nullptr) {
        if (e2q::FixPtr->_ok == e2::InitOk::I_Proc) {
            ret = e2::InitOk::I_Proc;
            if (e2q::FixPtr->_fix_symbols.size() > 0) {
                e2q::FixPtr->_ok = e2::InitOk::I_OK;
            }
        }
    }

    if (e2q::FinFabr != nullptr) {
        if (e2q::FinFabr->_ok == e2::InitOk::I_Proc) {
            ret = e2::InitOk::I_Proc;
            if (e2q::FinFabr->_fix_symbols.size() > 0) {
                e2q::FinFabr->_ok = e2::InitOk::I_OK;
            }
        }
    }

    return VALNUMBER(ret);
} /* -----  end of function isInit  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  fix
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void fix(const char* cfg)
{
    if (cfg == nullptr) {
        llog::bug("cfg is null");
        return;
    }
    int ret = access(cfg, R_OK);
    if (ret == -1) {
        llog::bug(llog::format("file: %s not exist \n", cfg));
        return;
    }
    if (e2q::FixPtr != nullptr) {
        e2q::FixPtr->_fix_cfg = std::string(cfg);
    }
    else if (e2q::FinFabr != nullptr) {
        e2q::FinFabr->_fix_cfg = std::string(cfg);
    }
    else {
        llog::bug("FixPtr or FinFabr is nullptr!");
    }

} /* -----  end of function fix  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  mkkf
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void mkkf(const char* source)
{
    if (source == nullptr) {
        llog::bug("source or topic not  nullptr");
        return;
    }

    if (e2q::FinFabr != nullptr) {
        e2q::FinFabr->_source = std::string(source);

        e2q::FinFabr->_csv_kafka = MKType::mk_kafka;
    }
    else if (e2q::FixPtr != nullptr) {
        e2q::FixPtr->_source = std::string(source);
    }

} /* -----  end of function mkkf  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  topic_tick
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void topic_tick(const char* topic)
{
    FIN_FABR_IS_NULL();

    if (topic == nullptr || e2q::FinFabr == nullptr) {
        llog::bug("source or topic not  nullptr");
        return;
    }
    e2q::FinFabr->_topic = std::string(topic);
} /* -----  end of function topic_tick  ----- */

/*
mount -t proc proc /proc
 * ===  FUNCTION  =============================
 *
 *         Name:  topic_log
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void topic_log(const char* topic)
{
    if (topic == nullptr) {
        llog::bug("source or topic not  nullptr");
        return;
    }

#ifdef KAFKALOG

    std::string host = "";
    if (e2q::FinFabr != nullptr) {
        host = e2q::FinFabr->_source;
    }
    else if (e2q::FixPtr != nullptr) {
        host = e2q::FixPtr->_source;
    }
    if (host.length() == 0) {
        llog::bug("source or topic not  nullptr");
        return;
    }

    std::string str_topic = std::string(topic);
    auto log_fun = [](std::string host, std::string topic) {
        e2q::log.init(host, topic);
    };  // -----  end lambda  -----
    THREAD_FUN(log_fun, host, str_topic);

#endif

} /* -----  end of function topic_log  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  topic_process_status
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void topic_process_status(const char* topic)
{
    FIN_FABR_IS_NULL();
    if (topic == nullptr) {
        llog::bug("source or topic not  nullptr");
        return;
    }

    e2q::FinFabr->_process_topic = std::string(topic);

} /* -----  end of function topic_process_status  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  mkcsv
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void mkcsv(const char* source, const char* symbol)
{
    FIN_FABR_IS_NULL();
    if (source == nullptr || symbol == nullptr) {
        llog::bug("path , symbol, code not  nullptr");
        return;
    }

    e2q::FinFabr->_source = std::string(source);
    e2q::FinFabr->_csv_kafka = MKType::mk_csv;

} /* -----  end of function mkcsv  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  mktype
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *   csv 的时候，需要的, 到时候再调
 * ============================================
 */
void mktype(e2::Int_e tb)
{
    FIN_FABR_IS_NULL();
    tb = NUMBERVAL(tb);
    e2q::FinFabr->_tick_bar = (e2::MKType)tb;
} /* -----  end of function mktype  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  tframe
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void tframe(e2::Int_e t)
{
    if (e2q::FixPtr == nullptr) {
        e2q::elog::bug("FixPtr is null!");
        return;
    }
    t = NUMBERVAL(t);
    e2::TimeFrames tf = e2q::EnumValid(t);

    if (std::find(std::begin(e2q::FixPtr->_tf), std::end(e2q::FixPtr->_tf),
                  tf) == std::end(e2q::FixPtr->_tf)) {
        e2q::FixPtr->_tf.push_back(tf);
    }

} /* -----  end of function tframe  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  deftframe
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e deftframe()
{
    FIX_PTR_IS_NULL_RETURN();
    return VALNUMBER(e2q::FixPtr->_current_tf);
} /* -----  end of function deftframe  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  tframelength
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e tframelength()
{
    FIX_PTR_IS_NULL_RETURN();

    e2::Int_e ret = e2q::FixPtr->_tf.size();
    return VALNUMBER(ret);
} /* -----  end of function tframelength  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  gettframe
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e gettframe(e2::Int_e idx)
{
    FIX_PTR_IS_NULL_RETURN();

    idx = NUMBERVAL(idx);
    if (e2q::FixPtr->_tf.size() == 0) {
        return 0;
    }
    idx = idx % e2q::FixPtr->_tf.size();
    if (e2q::FixPtr->_tf.at(idx) == 0) {
        return 0;
    }
    e2::TimeFrames tf = e2q::FixPtr->_tf.at(idx);
    return VALNUMBER(tf);
} /* -----  end of function gettframe  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  index
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  报价是不是以  index 为准
 * ============================================
 */
e2::Int_e index()
{
    FIX_PTR_IS_NULL_RETURN();

    return e2q::FixPtr->_offers;
} /* -----  end of function index  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  offers
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  报价方式
 * ============================================
 */
void offers(e2::Int_e o)
{
    FIX_PTR_IS_NULL();

    switch (o) {
        case e2::Offers::OF_Index:
            e2q::FixPtr->_offers = e2::Offers::OF_Index;
            break;
        case e2::Offers::OF_Tick:
            e2q::FixPtr->_offers = e2::Offers::OF_Tick;
            break;
        default:
            e2q::FixPtr->_offers = e2::Offers::OF_Index;
            break;
    }

} /* -----  end of function offers  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  OfferTime
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *   min time >= 100ms
 * ============================================
 */
void OfferTime(e2::Int_e t)
{
    FIN_FABR_IS_NULL();

    t = NUMBERVAL(t);

    if (t < 50) {
        t = 50;
    }

    e2q::FinFabr->_offer_time = t;

} /* -----  end of function OfferTime  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  TradeTime
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void TradeTime(e2::Int_e open_hour, e2::Int_e open_min, e2::Int_e close_hour,
               e2::Int_e close_min)
{
    FIN_FABR_IS_NULL();
    if (e2q::FinFabr->_tradetime.size() == 0) {
        e2q::TradeTime tt;
        tt.open_hour = NUMBERVAL(open_hour);
        tt.open_min = NUMBERVAL(open_min);
        tt.close_hour = NUMBERVAL(close_hour);
        tt.close_min = NUMBERVAL(close_min);

        e2q::FinFabr->_tradetime.push_back(tt);
    }

} /* -----  end of function TradeTime  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  PendingExpirationTime
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void PendingExpirationTime(e2::Int_e second)
{
    FIN_FABR_IS_NULL();
    e2q::FinFabr->_pending_expiration_time = NUMBERVAL(second);
    if (e2q::FinFabr->_pending_expiration_time < 0) {
        e2q::FinFabr->_pending_expiration_time = 0;
    }

} /* -----  end of function PendingExpirationTime  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  SwapRate
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void SwapRate(e2::Int_e rate)
{
    FIN_FABR_IS_NULL();
    e2q::FinFabr->_order_swap_rate = (double)NUMBERVAL(rate);
    if (e2q::FinFabr->_order_swap_rate < 0) {
        e2q::FinFabr->_order_swap_rate = 0;
    }
} /* -----  end of function SwapRate  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  gmtime
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e gmtime()
{
    e2q::UtilTime ut;

    long gmt = ut.offset_gmt();
    if (gmt > 0) {
        gmt = gmt / (60 * 60);
    }

    return VALNUMBER(gmt);
} /* -----  end of function gmtime  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  EnableGmt
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void EnableGmt()
{
    FIX_PTR_IS_NULL();
    e2q::FixPtr->_gmt = 1;
} /* -----  end of function EnableGmt  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  commission
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void commission(e2::Int_e cms, const char* ccy)
{
    FIN_FABR_IS_NULL();

    e2q::FinFabr->_commission = NUMBERVAL(cms);
    e2q::FinFabr->_ccy = std::string(ccy);

} /* -----  end of function commission  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  QuantId
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  当前策略的 id
 * ============================================
 */
void QuantId(e2::Int_e id)
{
    FIX_PTR_IS_NULL();

    std::thread::id _id = std::this_thread::get_id();
    if (e2q::FixPtr->_quantId.count(_id) == 0) {
        e2q::FixPtr->_quantId.insert({_id, {id, 0}});
    }
    else {
        e2q::FixPtr->_quantId[_id].first = id;
    }
} /* -----  end of function QuantId  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  GenerateQuantId
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void GenerateQuantId() {} /* -----  end of function GenerateQuantId  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  CurrentQuantId
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e CurrentQuantId()
{
    FIX_PTR_IS_NULL_RETURN();

    std::thread::id _id = std::this_thread::get_id();
    if (e2q::FixPtr->_quantId.count(_id) == 0) {
        return 0;
    }

    e2::Int_e ret = e2q::FixPtr->_quantId[_id].first;
    return ret;
} /* -----  end of function CurrentQuantId  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  TradeMode
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void TradeMode(e2::SymbolTradeMode m)
{
    FIN_FABR_IS_NULL();

    e2::SymbolTradeMode tm = (e2::SymbolTradeMode)NUMBERVAL(m);
    switch (tm) {
        case e2::SymbolTradeMode::M_Disabled:
            e2q::FinFabr->_trade_mode = e2::SymbolTradeMode::M_Disabled;
            break;
        case e2::SymbolTradeMode::M_LongOnly:
            e2q::FinFabr->_trade_mode = e2::SymbolTradeMode::M_LongOnly;
            break;
        case e2::SymbolTradeMode::M_ShortOnly:
            e2q::FinFabr->_trade_mode = e2::SymbolTradeMode::M_ShortOnly;
            break;
        case e2::SymbolTradeMode::M_CloseOnly:
            e2q::FinFabr->_trade_mode = e2::SymbolTradeMode::M_CloseOnly;
            break;
        default:
            e2q::FinFabr->_trade_mode = e2::SymbolTradeMode::M_Full;
            break;
    }
} /* -----  end of function TradeMode  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  QuantVersion
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void QuantVersion(e2::Int_e major, e2::Int_e minor, e2::Int_e patch)
{
    FIN_FABR_IS_NULL();

    char* field = nullptr;
    char* val = nullptr;
    e2q::FinFabr->_e2l_ver.maj = (int)NUMBERVAL(abs(major));
    e2q::FinFabr->_e2l_ver.min = (int)NUMBERVAL(abs(minor));
    e2q::FinFabr->_e2l_ver.patch = (int)NUMBERVAL(abs(patch));
    std::string qversion = "";
    if (e2q::FinFabr->_QuantVerId > 0 || e2q::GlobalDBPtr == nullptr) {
        return;
    }
    char* v = nullptr;
    std::size_t len =
        snprintf(NULL, 0, "%d.%d.%d", e2q::FinFabr->_e2l_ver.maj,
                 e2q::FinFabr->_e2l_ver.min, e2q::FinFabr->_e2l_ver.patch) +
        1;
    v = MALLOC(char, len);
    if (v == nullptr) {
        llog::bug("malloc is nullptr");
        return;
    }
    snprintf(v, len, "%d.%d.%d", e2q::FinFabr->_e2l_ver.maj,
             e2q::FinFabr->_e2l_ver.min, e2q::FinFabr->_e2l_ver.patch);

    const char* fmt =
        "SELECT id  FROM trade_info WHERE version = '%s' LIMIT 1;";
    std::string sql = llog::format(fmt, v);

    std::size_t idx = e2q::GlobalDBPtr->getId();
    e2q::Pgsql* gsql = e2q::GlobalDBPtr->ptr(idx);
    if (gsql == nullptr) {
        e2q::GlobalDBPtr->release(idx);
        RELEASE(v);
        return;
    }
    gsql->update_table("trade_info");
    gsql->update_field("active", 0);
    UpdateCommit(gsql);

    bool r = SelectSQL(gsql, sql);
    if (r && gsql->tuple_size() > 0) {
        gsql->OneHead(&field, &val);
        if (val != nullptr) {
            e2q::FinFabr->_QuantVerId = parse_int(val);
        }
    }
    else {
        e2q::UtilTime ut;
        gsql->insert_table("trade_info");
        gsql->insert_field("version", v);
        gsql->insert_field("desz", v);
        gsql->insert_field("ctime", ut.time());
        gsql->insert_return("id");
        r = InsertCommit(gsql);

        if (r) {
            gsql->OneHead(&field, &val);
            if (val != nullptr) {
                e2q::FinFabr->_QuantVerId = parse_int(val);
            }
        }
    }

    gsql->update_table("trade_info");
    gsql->update_field("active", 1);
    gsql->update_condition("id", e2q::FinFabr->_QuantVerId);
    UpdateCommit(gsql);

    e2q::GlobalDBPtr->release(idx);

    RELEASE(v);

} /* -----  end of function QuantVersion  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  VersionId
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e VersionId()
{
    if (e2q::FinFabr != nullptr) {
        return VALNUMBER(e2q::FinFabr->_QuantVerId);
    }

    if (e2q::FixPtr != nullptr) {
        return VALNUMBER(e2q::FixPtr->_QuantVerId);
    }

    return 0;
} /* -----  end of function VersionId  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  LastVerId
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e LastVerId()
{
    if (e2q::GlobalDBPtr == nullptr) {
        return 0;
    }
    char* field = nullptr;
    char* val = nullptr;
    e2::Int_e id = 0;
    std::size_t idx = e2q::GlobalDBPtr->getId();
    e2q::Pgsql* gsql = e2q::GlobalDBPtr->ptr(idx);
    if (gsql == nullptr) {
        e2q::GlobalDBPtr->release(idx);
        return id;
    }
    std::string sql = "SELECT id FROM trade_info ORDER BY id DESC LIMIT 1;";

    bool r = SelectSQL(gsql, sql);
    if (r && gsql->tuple_size() > 0) {
        gsql->OneHead(&field, &val);
        id = parse_int(val);
    }

    e2q::GlobalDBPtr->release(idx);

    return VALNUMBER(id);
} /* -----  end of function LastVerId  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  LotAndShare
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void LotAndShare(e2::Int_e e)
{
    FIN_FABR_IS_NULL();

    double lots = (double)NUMBERVAL(e);

    e2q::FinFabr->_lot_and_share = lots;
} /* -----  end of function LotAndShare  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  CurrentLS
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e CurrentLS()
{
    e2::Int_e ret = 0;
    if (e2q::FinFabr != nullptr) {
        ret = VALNUMBER(e2q::FinFabr->_lot_and_share);
    }

    if (e2q::FixPtr != nullptr) {
        ret = VALNUMBER(e2q::FixPtr->_lot_and_share);
    }
    return ret;
} /* -----  end of function CurrentLS  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  whois
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
e2::Int_e whois()
{
    e2::Int_e ret = VALNUMBER(e2::OMSRisk::I_BROKER);
    if (e2q::FixPtr != nullptr) {
        ret = VALNUMBER(e2::OMSRisk::I_EA);
    }
    else {
        std::thread::id _id = std::this_thread::get_id();
        if (_id == e2q::global_id_class[0]) {
            ret = VALNUMBER(e2::OMSRisk::I_OMS);
        }
    }

    return ret;
} /* -----  end of function whois  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  ConfigShow
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 * 显示当前的配置，包括ea 和 oms 端
 * ============================================
 */
void ConfigShow()
{
    bprinter::TablePrinter tp(&e2q::GlobalMainArguments.log_io);

    tp.set_flush_left();
    tp.AddColumn("name", 15);
    tp.AddColumn("value", 35);

    std::string fix_cfg = "";

    tp.PrintHeader();

    if (e2q::FixPtr != nullptr) {
        fix_cfg = e2q::FixPtr->_fix_cfg;
        tp << "fix cfg" << fix_cfg;
        tp << "kafka" << e2q::FixPtr->_source;
        tp << "csv_kafka" << MKType::mk_kafka;
        tp << "tf size" << e2q::FixPtr->_tf.size();
        std::string tf = "";
        for (size_t idx = 0; idx < e2q::FixPtr->_tf.size(); idx++) {
            tf = "tf_" + std::to_string(idx);

            tp << tf << e2q::FixPtr->_tf.at(idx);
        }
        tp << "gmt" << (e2q::FixPtr->_gmt == 0 ? 0 : 1);
        tp << "cash" << llog::format("%.5f", e2q::FixPtr->_cash.total_cash);
        tp << "all Postion"
           << llog::format("%.5f", e2q::FixPtr->_cash.all_postion);
        tp << "thread Postion" << e2q::FixPtr->_cash._thread_pos.size();
        tp << "thread size" << e2q::FixPtr->_cash._tsize;
        tp << "offers" << e2q::FixPtr->_offers;
        tp << "thread number"
           << e2q::e2l_thread_num.load(std::memory_order_acquire);
    }
    else if (e2q::FinFabr != nullptr) {
        fix_cfg = e2q::FinFabr->_fix_cfg;

        std::string eversion = llog::format(
            "%d.%d.%d", e2q::FinFabr->_e2l_ver.maj, e2q::FinFabr->_e2l_ver.min,
            e2q::FinFabr->_e2l_ver.patch);

        std::string tread_time = "";
        if (e2q::FinFabr->_tradetime.size() > 0) {
            tread_time = llog::format("%02ld:%02ld - %02ld:%02ld",
                                      e2q::FinFabr->_tradetime.at(0).open_hour,
                                      e2q::FinFabr->_tradetime.at(0).open_min,
                                      e2q::FinFabr->_tradetime.at(0).close_hour,
                                      e2q::FinFabr->_tradetime.at(0).close_min);
        }

        tp << "fix cfg" << fix_cfg;
        tp << "kafka" << e2q::FinFabr->_source;
        tp << "csv_kafka" << e2q::FinFabr->_csv_kafka;
        tp << "topic" << e2q::FinFabr->_topic;
        tp << "trade time" << tread_time;
        tp << "ccy" << e2q::FinFabr->_ccy;
        tp << "commission" << llog::format("%.5f", e2q::FinFabr->_commission);
        tp << "trade mode" << e2q::FinFabr->_trade_mode;
        tp << "lot and share"
           << llog::format("%.5f", e2q::FinFabr->_lot_and_share);
        tp << "Settlement" << (e2q::FinFabr->_settlement == 0 ? 0 : 1);
        tp << "SettlInst" << e2q::FinFabr->_ME;
        tp << "MatchEventInit" << e2q::FinFabr->_sim;
        tp << "BrokerBook" << e2q::FinFabr->_BookType;
        tp << "SymbolOnlyForEA" << e2q::FinFabr->_fix_symbol_only_for_ea;
        tp << "version" << eversion;
    }

    tp.PrintFooter();
} /* -----  end of function ConfigShow  ----- */

}  // namespace e2l
