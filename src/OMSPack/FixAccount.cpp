/*
 * =====================================================================================
 *
 *       Filename:  FixAccount.cpp
 *
 *    Description:  FixAccount
 *
 *        Version:  1.0
 *        Created:  2024年01月16日 09时07分06秒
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
#include "OMSPack/FixAccount.hpp"

#include <quickfix/fix44/OrderStatusRequest.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "E2L/E2LType.hpp"
#include "E2LScript/ExternClazz.hpp"
#include "Toolkit/GlobalConfig.hpp"
#include "Toolkit/Norm.hpp"
#include "Toolkit/Util.hpp"
#include "Toolkit/UtilTime.hpp"
#include "Toolkit/eLog.hpp"
#include "assembler/BaseType.hpp"
#include "libs/kafka/protocol/proto.hpp"
#include "quickfix/FixFields.h"
#include "quickfix/FixValues.h"
#include "quickfix/Session.h"
#include "quickfix/fix44/BidResponse.h"
#include "quickfix/fix44/MessageCracker.h"
#include "quickfix/fix44/QuoteStatusReport.h"

namespace e2q {

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::FixAccount
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FixAccount::FixAccount() {
} /* -----  end of function FixAccount::FixAccount  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::onMessage(const FIX44::QuoteCancel&, const FIX::SessionID& sid)
{
    _fq.quit();

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::QuoteRequest
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::QuoteRequest(std::vector<std::size_t>& symbols, int isRet)
{
#ifdef DEBUG
    elog::info("QuoteRequest");
#endif

    FIX44::QuoteRequest quoteReq =
        FIX44::QuoteRequest(FIX::QuoteReqID(UUidGen()));
    quoteReq.setField(genClOrdID());
    FIX44::QuoteRequest::NoRelatedSym relateGroup;
    std::size_t size_sym = symbols.size();

    FIX::PutOrCall pc;
    if (isRet) {
        // 需要 MassQuote
        pc.setValue(FIX::PutOrCall_CALL);
    }
    else {
        // 不需要了
        pc.setValue(FIX::PutOrCall_PUT);
    }

    // size_sym == 0
    // OnlyEA::LOCKFOREA 一般是这个情况的
    // size_sym > 0
    // 正式申请订阅
    if (size_sym > 0) {
        /**
         * 作为向 broker 申请 的现金字段
         */
        if (FixPtr->_cash.isApplyOk == false) {
            FIX::CashOrderQty coq;
            coq.setValue(FixPtr->_cash.total_cash);

            relateGroup.setField(coq);
        }
        relateGroup.setField(pc);
        quoteReq.addGroup(relateGroup);

        relateGroup.clear();
        for (auto _sym : symbols) {
            FIX::Symbol sym(std::to_string(_sym));
            relateGroup.setField(sym);

            quoteReq.addGroup(relateGroup);
        }
    }
    else {
        FIX::CashOrderQty coq;
        coq.setValue(0);
        relateGroup.setField(coq);

        relateGroup.setField(pc);

        quoteReq.addGroup(relateGroup);
    }

    defHeader(quoteReq.getHeader());

    try {
        FIX::Session::sendToTarget(quoteReq);
    }
    catch (FIX::SessionNotFound& s) {
        elog::bug(s.what());
    }

} /* -----  end of function FixAccount::QuoteRequest  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  kafka to MassQuote
 * ============================================
 */
void FixAccount::onMessage(const FIX44::MassQuote& msg, const FIX::SessionID&)
{
    FIX_PTR_IS_NULL();
    // elog::echo(msg.toXML());
#ifdef DEBUG
    elog::info("MassQuote");
#endif

    FIX44::MassQuote::NoQuoteSets nqs;
    FIX44::MassQuote::NoQuoteSets::NoQuoteEntries pid;
    FIX44::MassQuote::NoQuoteSets::NoQuoteEntries::NoEvents pdate;

    FIX::Symbol symbol;
    FIX::DefOfferSize offsize;
    FIX::QuoteEntryID qeid;
    FIX::UnderlyingQty qty;

    msg.getFieldIfSet(offsize);
    // AnalyBeam 在这儿使用的
    FixPtr->_offer_time = offsize.getValue();

    // 保证金率
    FIX::DefBidSize dbs;
    msg.getFieldIfSet(dbs);
    FixPtr->_margin_rate = dbs.getValue();

    // order swap rate
    FIX::DefOfferSize rate;
    msg.getFieldIfSet(rate);
    FixPtr->_order_swap_rate = rate.getValue();

    int count = 0, pids = 0, num;
    if (!msg.hasGroup(nqs)) {
        return;
    }

    count = msg.groupCount(nqs.field());
    FIX::EventDate edate;
    std::string dates = "";

    // 如果不存在，就在这儿加上吧
    // 如果程序没有特定的股票选择，那么就会自动选择所有的股票
    std::size_t number_symbols = FixPtr->_symbols.size();

    std::size_t cfi_code = 0;

    for (int m = 1; m <= count; m++) {
        msg.getGroup(m, nqs);

        bool b = nqs.getFieldIfSet(qty);
        if (b) {
            FixPtr->_lot_and_share = qty.getValue();
        }
        if (!nqs.hasGroup(pid)) {
            continue;
        }
        pids = nqs.groupCount(pid.field());
        if (pids == 0) {
            elog::bug("pids is 0!");
            return;
        }
        for (int n = 1; n <= pids; n++) {
            nqs.getGroup(n, pid);
            pid.getFieldIfSet(symbol);
            pid.getFieldIfSet(qeid);

            cfi_code = parse_int64(qeid.getValue().c_str());
            if (cfi_code >= 0) {
                FixSymbolType info{symbol, DoIAction::LIST, OnlyEA::FORANLYONE};
                FixPtr->_fix_symbols.insert({cfi_code, info});

                if (number_symbols == 0 && cfi_code > 0) {
                    if (std::find(FixPtr->_symbols.begin(),
                                  FixPtr->_symbols.end(),
                                  cfi_code) == FixPtr->_symbols.end()) {
                        elog::echo("tolist cfi:", cfi_code);
                        FixPtr->_symbols.push_back(cfi_code);
                    }
                }
            }

            num = pid.groupCount(pdate.field());
            TradeTime tt;
            if (FixPtr->_tradetime.size() == 0) {
                for (int idx = 1; idx <= num; idx++) {
                    pid.getGroup(idx, pdate);
                    pdate.getField(edate);
                    dates = edate.getValue();
                    for (std::size_t l = 0; l < dates.length(); l += 2) {
                        int ll = parse_int(dates.substr(l, 2).c_str());
                        //    elog::echo(ll);
                        if (l == 0) {
                            tt.open_hour = ll;
                        }
                        else if (l == 2) {
                            tt.open_min = ll;
                        }
                        else if (l == 4) {
                            tt.close_hour = ll;
                        }
                        else {
                            tt.close_min = ll;
                        }
                    }

                    FixPtr->_tradetime.push_back(tt);
                }
            }
        }
    }

    if (number_symbols == 0) {
        // 动态才需要再处理一次
        QuoteRequest(FixPtr->_symbols, 0);
    }
    // else {
    //  > 0 的时候，不再验证了，反正在 BeamObj
    //  这儿可以验证的
    // }

    if (_source_ptr == nullptr) {
        elog::bug("_source_ptr is nullptr!");
        return;
    }
    size_t ctype = typeid(ContainerStash).hash_code();
    ContainerStashSharePtr _cnt_ptr = _source_ptr->fetch<ContainerStash>(ctype);

    if (_cnt_ptr == nullptr) {
        elog::bug("OHLCBeam ContainerStash ptr is nullptr! ctype:", ctype);
        return;
    }
    // elog::echo("init ...");
    _cnt_ptr->data_ptr->InitCell();

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *   上市退市
 * ============================================
 */
void FixAccount::onMessage(const FIX44::Quote& message,
                           const FIX::SessionID& sid)
{
    // elog::echo(message.toXML());

    FIX::Symbol symbol;
    FIX::QuoteID funix_time;
    FIX::QuoteType qt;
    FIX::QuoteReqID cfi_code;
    FIX::OfferSize os;

    message.getFieldIfSet(symbol);
    message.getFieldIfSet(qt);
    message.getFieldIfSet(cfi_code);
    message.getFieldIfSet(funix_time);
    message.getFieldIfSet(os);

    std::uint32_t cfiCode = parse_int(cfi_code.getValue().c_str());
    std::uint64_t unix_time = parse_int64(funix_time.getValue().c_str());

    std::uint16_t count_down = (std::uint16_t)os.getValue();

    if (qt == FIX::QuoteType_TRADEABLE) {
        // DoIAction::LIST
        if (FixPtr->_fix_symbols.count(cfiCode) == 0) {
            FixSymbolType info{symbol, DoIAction::LIST, OnlyEA::FORANLYONE, 0,
                               1};
            FixPtr->_fix_symbols.insert({cfiCode, info});
        }
        else {
            elog::bug("bad fix_symbole: ", cfiCode);
        }
    }
    else {
        if (FixPtr->_fix_symbols.count(cfiCode) == 1) {
            FixPtr->_fix_symbols[cfiCode].dia = DoIAction::DELISTING;
            FixPtr->_fix_symbols[cfiCode].unix_time = unix_time;
            FixPtr->_fix_symbols[cfiCode].count_down = count_down;
            elog::echo("delisting cficode:", cfiCode);
        }
        else {
            elog::bug("cficode:", cfiCode);
        }
    }

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *   实际分配到账号的资金
 * ============================================
 */
void FixAccount::onMessage(const FIX44::QuoteResponse& message,
                           const FIX::SessionID&)
{
#ifdef DEBUG
    elog::info("QuoteResponse");
#endif

    FIX::MidPx px;
    message.getFieldIfSet(px);

    double cash = px.getValue();

    FixPtr->_cash.total_cash = cash;

    double sub_cash = 0;

    for (std::size_t m = 0; m < FixPtr->_cash._tsize; m++) {
        if (FixPtr->_cash._thread_pos.count(m) == 0) {
            elog::bug(" m:", m, " not in FixPtr->_cash._thread_pos");
            continue;
        }
        sub_cash = cash * FixPtr->_cash._thread_pos.at(m)._postion;
        FixPtr->_cash.add(m, sub_cash);
        // std::numeric_limits<double>::epsilon()
        FixPtr->_cash.total_cash -= sub_cash;
    }

    FixPtr->_cash.isApplyOk = true;

    History();

    elog::info("ea init ok");
} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::History
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  历史记录报价
 * ============================================
 */
void FixAccount::History()
{
    if (FixPtr->_symbols.size() == 0) {
        return;
    }
    if (GlobalMainArguments.bin_dir.length() > 0 &&
        GlobalMainArguments.number_for_bin_read >= 0) {
        // 读取历史记录

        std::size_t cfi = FixPtr->_symbols.at(0);
        if (FixPtr->_fix_symbols.count(cfi) == 0) {
            return;
        }
        std::string history_file = elog::format(
            "%s/%s_%ld.e2b", GlobalMainArguments.bin_dir.c_str(),
            FixPtr->_fix_symbols[cfi].symbol.c_str(), (cfi - E2QCfiStart));

        FILE* file_bin = fopen(history_file.c_str(), "rb");
        if (file_bin != NULL) {
#ifdef DEBUG
            int number_size = 0;
#endif
            char buffer[34] = {0};
            std::size_t bytes_read = 0;
            std::array<SeqType, trading_protocols> _call_data{0};
            MarketTickMessage mtm;

            while (true) {
                bytes_read = fread(buffer, 1, sizeof(buffer), file_bin);

                if (bytes_read < sizeof(buffer) || feof(file_bin)) {
                    break;
                }

                mtm.mtm(buffer + 1);

                _call_data[Trading::t_time] = mtm.unix_time;
                _call_data[Trading::t_frame] = mtm.frame;
                _call_data[Trading::t_side] = e2::Side::os_Buy;
                if (mtm.side != 'B') {
                    _call_data[Trading::t_side] = e2::Side::os_Sell;
                }

                _call_data[Trading::t_qty] = mtm.qty;
                _call_data[Trading::t_price] = mtm.price;
                _call_data[Trading::t_adjprice] = mtm.price;
                _call_data[Trading::t_msg] = mtm.number;
                _call_data[Trading::t_stock] = mtm.CfiCode;

                _fq.handle(_call_data);

                TSleep(FixPtr->_offer_time);
#ifdef DEBUG

                number_size++;
#endif
            }
            fclose(file_bin);
#ifdef DEBUG

            elog::echo("history:", history_file, " number_size:", number_size);
#endif
        }

        else {
            elog::echo("not found history:", history_file);
        }
    }

    QuoteStatusReport(1);
    GlobalMainArguments.number_for_bin_read = -1;
} /* -----  end of function FixAccount::History  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::onMessage(const FIX44::Heartbeat& message,
                           const FIX::SessionID&)
{
    elog::echo("2");

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::TestRequest
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::TestRequest()
{
    FIX44::TestRequest tr(FIX::TestReqID("2"));

    defHeader(tr.getHeader());
    try {
        FIX::Session::sendToTarget(tr);
    }
    catch (FIX::SessionNotFound& s) {
        elog::bug(s.what());
    }
    catch (std::exception& e) {
        elog::bug(e.what());
    }
} /* -----  end of function FixAccount::TestRequest  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::QuoteStatusReport
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  1 ,准备好了
 *  0 ,账号退出
 * ============================================
 */
void FixAccount::QuoteStatusReport(int status)
{
    FIX44::QuoteStatusReport qsr(FIX::QuoteID("1"));

    FIX::QuoteStatus stat;
    stat.setValue(status);
    qsr.setField(stat);
    defHeader(qsr.getHeader());

    try {
        FIX::Session::sendToTarget(qsr);
    }
    catch (FIX::SessionNotFound& s) {
        elog::bug(s.what());
    }
    catch (std::exception& e) {
        elog::bug(e.what());
    }
} /* -----  end of function FixAccount::QuoteStatusReport  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  可以进入接收 ticket 报价
 * ============================================
 */
void FixAccount::onMessage(const FIX44::MarketDataSnapshotFullRefresh& message,
                           const FIX::SessionID& sid)
{
    if (FixPtr->_symbols.size() == 0) {
        elog::echo("Maret refresh size: ", FixPtr->_symbols.size());
        return;
    }
    FIX::MDEntryPx px;
    FIX::Factor fact;
    FIX::MDEntryTime time;
    FIX::MDEntryType side;
    FIX::MDEntrySize qty;
    FIX::Symbol symbol;
    FIX::MDReqID mid;
    FIX::PriceDelta adjpx;
    UtilTime ut;
    std::array<SeqType, trading_protocols> data;
    FIX44::MarketDataSnapshotFullRefresh::NoMDEntries md;
    if (!message.hasGroup(md)) {
        elog::bug("not found ticket!");
        return;
    }
    try {
        int num = message.groupCount(md.field());
        message.getField(symbol);

        message.getField(mid);
        message.getField(fact);

        for (int m = 1; m <= num; m++) {
            message.getGroup(m, md);

            md.getField(px);
            md.getField(time);
            md.getField(side);
            md.getField(qty);
            md.getField(adjpx);

            data[Trading::t_time] =
                (SeqType)parse_int64(time.getString().c_str());
            data[Trading::t_frame] =
                (SeqType)parse_int64(fact.getString().c_str());

            data[Trading::t_side] =
                (SeqType)parse_int64(side.getString().c_str());
            data[Trading::t_qty] =
                (SeqType)parse_int64(qty.getString().c_str());
            data[Trading::t_price] =
                (SeqType)parse_int64(px.getString().c_str());
            data[Trading::t_adjprice] =
                (SeqType)parse_int64(adjpx.getString().c_str());

            data[Trading::t_msg] =
                (SeqType)parse_int64(mid.getString().c_str());
            data[Trading::t_stock] =
                (SeqType)parse_int64(symbol.getString().c_str());

            _fq.handle(data);

            std::size_t cfiCode = data[Trading::t_stock];
            if (FixPtr->_fix_symbols.count(cfiCode) == 0) {
                continue;
            }

            // 以后再优化吧
            if (data[Trading::t_qty] == 0 &&
                FixPtr->_fix_symbols[cfiCode].dia == DoIAction::LIST) {
                // 涨跌板
                FixPtr->_fix_symbols[cfiCode].dia = DoIAction::THROWOUT;
#ifdef DEBUG
                elog::info("ticket THROWOUT cfi:", cfiCode,
                           " day:", ut.toDate(data[Trading::t_time]));
#endif
            }

            if (data[Trading::t_qty] > 0 &&
                FixPtr->_fix_symbols[cfiCode].dia == DoIAction::THROWOUT) {
                // 涨跌板
                FixPtr->_fix_symbols[cfiCode].dia = DoIAction::LIST;
#ifdef DEBUG
                elog::info("ticket list cfi:", cfiCode,
                           " day:", ut.toDate(data[Trading::t_time]));
#endif
            }

            delisting(cfiCode, data[Trading::t_time], sid);
        }
    }
    catch (FIX::FieldNotFound& f) {
        elog::bug(f.what(), " field:", f.field);
    }
    catch (std::exception& e) {
        elog::bug(e.what());
    }

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::delisting
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  是不是要退市了
 * ============================================
 */
void FixAccount::delisting(std::size_t cfiCode, std::uint64_t dtime,
                           const FIX::SessionID& sid)

{
    if (FixPtr->_fix_symbols.count(cfiCode) == 0) {
        return;
    }
    if (cfiCode == 0 ||
        FixPtr->_fix_symbols[cfiCode].dia != DoIAction::DELISTING) {
        return;
    }
    if (_is_end) {
        elog::echo("ending");
        return;
    }

    // 在这儿就需要准备退市了
    // 在没有订单就直接退出来了
    std::size_t count = 0;

    auto fun = [&count](e2::Int_e qid, OrderInfoMap oim) {
        for (auto it : oim) {
            if (it.second.trading == e2q::TradeStatus::PENDING ||
                it.second.trading == e2q::TradeStatus::PARTIALLY_FILLED ||
                it.second.trading == e2q::TradeStatus::MARKET ||
                it.second.trading == e2q::TradeStatus::CLOSEING) {
                count++;
            }
        }
        return true;
    };  // -----  end lambda  -----

    FixPtr->_OrderIds.for_each(fun);

    if (count == 0 && FixPtr->_fix_symbols[cfiCode].count_down > 0) {
        FixPtr->_fix_symbols[cfiCode].count_down = 0;
        elog::info("quit delisting:", cfiCode);
        _fq.quit();
    }
    // else {
    //     elog::info("count:", count,
    //                " down:", FixPtr->_fix_symbols[cfiCode].count_down);
    // }

} /* -----  end of function FixAccount::delisting  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::ExitCode
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::ExitCode(std::size_t cfiCode)
{
    if (FixPtr->_fix_symbols.count(cfiCode) == 0) {
        return;
    }

    if (FixPtr->_fix_symbols.at(cfiCode).dia != DoIAction::DELISTING) {
        return;
    }

    FixPtr->_fix_symbols[cfiCode].count_down = 0;

    std::size_t gidx = GlobalDBPtr->getId();

    Pgsql* gsql = GlobalDBPtr->ptr(gidx);
    std::string table = "public.";
    if (gsql != nullptr) {
        gsql->update_table("stockinfo");

        gsql->update_field("dtime",
                           (FixPtr->_fix_symbols[cfiCode].unix_time / 1000));
        std::string cont = elog::format("symbol=%d and verid=%d and dtime = 0",
                                        (int)cfiCode, FixPtr->_QuantVerId);
        gsql->update_condition(cont);

        UpdateCommit(gsql);

        elog::echo("unix_time:", FixPtr->_fix_symbols[cfiCode].unix_time,
                   " cfi:", cfiCode);
    }

    GlobalDBPtr->release(gidx);
} /* -----  end of function FixAccount::ExitCode  ----- */
/*
 * ===  FUNCTION  fsafdsa
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::onMessage(const FIX44::MarketDataRequestReject& message,
                           const FIX::SessionID&)
{
    elog::echo("11");

} /* -----  end of function FixAccount::onMessage  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *   分红报表
 * ============================================
 */
void FixAccount::onMessage(const FIX44::QuoteStatusReport& message,
                           const FIX::SessionID&)
{
    // elog::echo(message.toXML());
    FIX::Symbol symobl;
    FIX::MaturityDate ymd;
    FIX::StrikePrice cash;
    FIX::MktBidPx share;
    FIX::BidSize etype;
    FIX::OfferSize split;
    FIX44::QuoteStatusReport::NoPartyIDs relateGroup;

    message.getFieldIfSet(symobl);
    message.getFieldIfSet(ymd);
    message.getFieldIfSet(cash);
    message.getFieldIfSet(share);
    message.getFieldIfSet(etype);
    message.getFieldIfSet(split);

    exdi_type et;
    et._ymd = parse_int64(ymd.getValue().c_str());
    et._cash = cash.getValue();

    et._share = share.getValue();
    et._split = split.getValue();

    double splits =
        et._split > 0 ? ((et._split * 10.0 - 1.0) + et._share) : et._share;

    et._extype = (ExType)etype.getValue();
    SeqType sym = parse_int64(symobl.getValue().c_str());

    ExdiSymList.add(sym, et);

    int count = message.groupCount(relateGroup.field());
    FIX::PartyID pid;
    std::vector<long> ticks;

    if (count == 0) {
        return;
    }
    for (int m = 1; m <= count; m++) {
        message.getGroup(m, relateGroup);
        relateGroup.getField(pid);
        long tick = parse_int64(pid.getValue().c_str());
        ticks.push_back(tick);
    }
    e2::Int_e quantId = 0;
    std::string cl0id = "";
    for (auto it : FixPtr->_OrderIds.snapshot()) {
        for (auto oi : it.second) {
            if (oi.second.side == e2::Side::os_Sell ||
                oi.second.symbol != sym) {
                continue;
            }
            auto result1 =
                std::find(std::begin(ticks), std::end(ticks), oi.second.ticket);

            if (result1 == std::end(ticks)) {
                continue;
            }
            if (oi.second.trading == TradeStatus::MARKET) {
                // 分红的时候
                cl0id = oi.first;
                long qty = oi.second.qty;
                double all_cash = FixPtr->exdr_cash(qty, NUMBERVAL(et._cash));

                std::size_t thread_number = 0;
                if (FixPtr->_cash._tsize > 0) {
                    if (FixPtr->_cash.cl_thread.count(cl0id) > 0) {
                        thread_number = FixPtr->_cash.cl_thread.at(cl0id);
                    }
                    else {
                        elog::bug("error cl0id:", cl0id,
                                  " ticket:", oi.second.ticket);
                    }
                }
                FixPtr->_cash.append(thread_number, all_cash);

                quantId = it.first;

                FixPtr->_OrderIds[quantId].at(cl0id).qty =
                    FixPtr->_OrderIds[quantId].at(cl0id).openqty =
                        qty * (1.0 + NUMBERVAL(splits));
            }
        }
    }

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::onMessage(const FIX44::ExecutionReport& message,
                           const FIX::SessionID&)
{
    // elog::echo("ExecutionReport");
    //  elog::echo(message.toXML());

    FIX::OrderID ticket;
    FIX::ExecType exec;
    FIX::OrdStatus stat;
    FIX::Side side;
    FIX::LeavesQty leaveqty;
    FIX::CumQty cumqty;
    FIX::AvgPx avgpx;
    FIX::ClOrdID cl0id;
    FIX::Symbol symbol;
    FIX::OrderQty oqty;
    // 撮合剩余的 qty
    FIX::LastQty gap;
    FIX::RejectText rejtxt;
    FIX::OrdType ordtype;
    FIX::SecondaryOrderID soid;
    FIX::TradeDate tradeDate;
    FIX::ComplianceID fquantId;
    // 权益 或保证金
    FIX::SettlCurrFxRate sfr;
    // adj px
    FIX::LastParPx adjpx;

    // 手续费
    FIX::Commission coms;

    message.getFieldIfSet(exec);
    message.getFieldIfSet(stat);
    message.getFieldIfSet(side);
    message.getFieldIfSet(cumqty);
    message.getFieldIfSet(leaveqty);
    message.getFieldIfSet(avgpx);
    message.getFieldIfSet(cl0id);
    message.getFieldIfSet(symbol);
    message.getFieldIfSet(oqty);
    message.getFieldIfSet(ordtype);
    message.getFieldIfSet(soid);
    message.getFieldIfSet(tradeDate);
    message.getFieldIfSet(fquantId);
    message.getFieldIfSet(sfr);
    message.getFieldIfSet(adjpx);
    message.getFieldIfSet(coms);
    message.getFieldIfSet(gap);

    if (gap.getValue() > 0) {
        elog::echo("gap:", gap.getValue());
    }

    e2::Int_e quantId = parse_int64(fquantId.getValue().c_str());

    double margin = sfr.getValue();

    std::string key = cl0id.getValue();
    e2::OrdStatus ord_status = convert(stat);

    if (FixPtr->_OrderIds.count(quantId) == 0) {
        elog::echo("canceled :", quantId, " status:", ord_status);
        return;
    }

    if (!message.isSetField(ticket)) {
        // reject
        message.getFieldIfSet(rejtxt);
        FixPtr->_OrderIds.erase(quantId);
        elog::echo("reject and earse:", quantId);

        return;
    }
    message.getField(ticket);
    std::size_t tk = parse_int64(ticket.getValue().c_str());
    e2::Int_e closetck = atol(soid.getValue().c_str());

    std::size_t thread_number = 0;
    if (FixPtr->_cash.cl_thread.count(key) > 0) {
        thread_number = FixPtr->_cash.cl_thread.at(key);
    }

    if (exec.getValue() == FIX::OrdStatus_CANCELED) {
        // 1.只有在 match 状态下发生的, 用户主动删除订单还没有做
        // 所以这儿开平仓的 match 都有可能
        RejectOrCancelNewOrder(quantId, key, tk, closetck, thread_number,
                               false);

        return;
    }

    std::size_t oid_m = FixPtr->_OrderIds[quantId].count(key);
    e2::Int_e cumq = cumqty.getValue();
    e2::Int_e leave = leaveqty.getValue();
    long ctime = parse_int64(tradeDate.getValue().c_str());
    if (oid_m != 1) {
        elog::bug("not found cl0id:", key, " quantId:", quantId, " ticket",
                  ticket);
        return;
    }
    if (tk == 0) {
        elog::bug("ticket == 0: ", ticket.getValue());
        return;
    }
    // 清除价格
    FixPtr->_cash._price_gap = 0;

    if (margin > 0) {
        switch (ord_status) {
            case e2::OrdStatus::ost_New: {
                if (FixPtr->_cash.order_cash.count(tk) == 0) {
                    TraderData_t dtt;
                    dtt.adj_price = 0;
                    dtt.margin = margin;
                    dtt.equity = 0;
                    dtt.thread_number = thread_number;

                    FixPtr->_cash.order_cash.insert({tk, dtt});
                }
                else {
                    elog::bug("ticket error:", tk);
                }

                e2::Int_e price = FixPtr->_OrderIds[quantId].at(key).price;
                e2::Int_e qty = FixPtr->_OrderIds[quantId].at(key).qty;

                double expenditure = e2q::FixPtr->equity(price, qty);
                e2q::FixPtr->_cash.inc_freeze(thread_number, expenditure);

                FixPtr->_cash.inc(thread_number, margin);

                break;
            }
            case e2::OrdStatus::ost_Filled: {
                double commission = coms.getValue();
                if (commission > 0) {
                    FixPtr->_cash.inc(thread_number, commission);
                }

                if (closetck > 0) {
                    // close order
                    FixPtr->_cash.append(thread_number, margin);
                    // std::string balan = elog::format(
                    //     "total cash:%.3f, clostck:%ld, margin:%.3f",
                    //     e2q::FixPtr->_cash.total_cash, closetck, margin);
                    // elog::info(balan);
                    if (FixPtr->_cash.order_cash.count(closetck) == 1) {
                        FixPtr->_cash.order_cash.erase(closetck);
                    }
                    else {
                        elog::bug("closetck is error:", closetck);
                    }
                }
                else {
                    // fille open order

                    if (FixPtr->_cash.order_cash.count(tk) == 0) {
                        std::string equity = elog::format("%.2f", margin);
                        elog::bug("filled ticket:", tk, " margin:", equity,
                                  " stats:", stat.getValue(),
                                  " close:", closetck);
                    }
                    else {
                        double zemargin =
                            FixPtr->_cash.order_cash.at(tk).margin;
                        zemargin -= margin;
                        FixPtr->_cash.append(thread_number, zemargin);
                        //                        FixPtr->_cash.total_cash +=
                        //                        zemargin;
                        FixPtr->_cash.order_cash.at(tk).margin = margin;
                    }
                }

                break;
            }

            case e2::OrdStatus::ost_Partially_filled: {
                break;
            }
            default:
                elog::bug("default ticket:", tk, " stats:", stat.getValue(),
                          " close:", closetck);

                break;
        }
    }

    FixPtr->_OrderIds[quantId][key].ticket = tk;

    FixPtr->_OrderIds[quantId][key].stat = ord_status;

    FixPtr->_OrderIds[quantId][key].cumqty = cumq;
    FixPtr->_OrderIds[quantId][key].leavesqty = leave;
    FixPtr->_OrderIds[quantId][key].avgpx = VALNUMBER(avgpx.getValue());
    FixPtr->_OrderIds[quantId][key].tdate = ctime;
    FixPtr->_OrderIds[quantId][key].adjpx = VALNUMBER(adjpx.getValue());

    FixPtr->_OrderTicket.insert({tk, key});

    if (closetck > 0) {
        // is close order
        FixPtr->_OrderIds[quantId][key].closeTck = closetck;

        if (cumq == 0) {
            FixPtr->_OrderIds[quantId][key].trading = TradeStatus::PENDING;
        }
        else {
            FixPtr->_OrderIds[quantId][key].openqty -= cumq;

            if (FixPtr->_OrderIds[quantId][key].leavesqty == 0 ||
                stat == TradeStatus::FILLED) {
                FixPtr->_OrderIds[quantId][key].trading = TradeStatus::FILLED;

                // 修改 开仓的状态
                if (FixPtr->_OrderTicket.count(closetck) == 0) {
                    return;
                }
                key = FixPtr->_OrderTicket[closetck];
                FixPtr->_OrderIds[quantId][key].trading = TradeStatus::CLOSED;
            }
            else {
                FixPtr->_OrderIds[quantId][key].trading =
                    TradeStatus::PARTIALLY_FILLED;
            }
        }

        UpdateQuantProfit();
    }
    else {
        if (cumq == 0) {
            FixPtr->_OrderIds[quantId][key].trading = TradeStatus::PENDING;
        }
        else {
            FixPtr->_OrderIds[quantId][key].openqty += cumq;

            if (FixPtr->_OrderIds[quantId][key].leavesqty == 0) {
                FixPtr->_OrderIds[quantId][key].trading = TradeStatus::MARKET;
            }
            else {
                FixPtr->_OrderIds[quantId][key].trading =
                    TradeStatus::PARTIALLY_FILLED;
            }
        }
    }

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  1. 开仓的时候，不允许下单 stoporder ticket == 0
 *  2. 平仓的时候，不允许平仓 order_qyt ==0 or == -1 ticket > 0
 *  3. 开仓的时候， price or qty <=0 ticket == 0
 *  4. 已经订单完成，但 match 的时候出错了 ( buy or sell)
 *  5. 有可能订单完成，也有可能在 match 状态，catch 的error ,
 * ============================================
 */
void FixAccount::onMessage(const FIX44::OrderCancelReject& message,
                           const FIX::SessionID&)
{
    FIX::Text rejtext;
    FIX::OrderID ticket;
    FIX::OrigClOrdID aOrigClOrdID;
    FIX::CxlRejResponseTo aCxlRejResponseTo;
    FIX::OrdStatus ordstat;

    // 如果是平仓的话， 这个是平仓的值
    FIX::ClOrdID cl0id;
    std::size_t quantId = 0;
    message.getIfSet(rejtext);
    message.getIfSet(ticket);
    message.getIfSet(aOrigClOrdID);
    message.getIfSet(cl0id);
    message.getIfSet(aCxlRejResponseTo);
    message.getIfSet(ordstat);

    e2::Side _side = e2::Side::os_Buy;

    std::size_t oticket = 0;
    e2::Int_e closetck = 0;

    if (aCxlRejResponseTo.getValue() == '2') {
        // 平仓
        _side = e2::Side::os_Sell;
    }

    quantId = parse_int64(aOrigClOrdID.getValue().c_str());

    std::string key = cl0id.getValue();

    e2::Int_e tk = parse_int64(ticket.getValue().c_str());
    std::size_t thread_number = 0;
    if (FixPtr->_cash.cl_thread.count(key) > 0) {
        thread_number = FixPtr->_cash.cl_thread.at(key);
    }
    if (_side == e2::Side::os_Buy) {
        // 开仓
        // if (tk == 0) {
        // 开仓出现的
        // 1,3
        // tk > 0 这儿是 4, buy match出现的
        oticket = tk;
        closetck = 0;

        // elog::bug("quantid:", quantId, " ticket == 0: ", tk,
        //           " text:", rejtext.getValue());
    }
    else {
        // 平仓
        // 2, 4(sell)

        oticket = 0;
        closetck = tk;
        // elog::bug("quantid:", quantId, "ticket == 0: ", tk,
        //           " text:", rejtext.getValue());
    }

    RejectOrCancelNewOrder(quantId, key, oticket, closetck, thread_number,
                           true);

    if (rejtext.getLength() > 0) {
        // risk < 0;
        elog::bug("quantid:", quantId, " ticket == 0: ", tk,
                  " limit cash:", rejtext.getValue());
        FixPtr->_cash._price_gap = parse_int64(rejtext.getValue().c_str());
    }
    else {
        FixPtr->_cash._price_gap = 0;
    }
} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::onMessage(const FIX44::BidResponse& message,
                           const FIX::SessionID& sid)
{
    //  elog::info(message.toXML());

    FIX44::BidResponse::NoBidComponents nbc;

    FIX::Price price;
    FIX::ListID lid;

    Base64 base64;
    int counts = message.groupCount(nbc.field());
    std::string custem;
    size_t sz = 0;
    CustomMessage cmsg;

    for (int m = 1; m <= counts; m++) {
        message.getGroup(m, nbc);
        if (nbc.isEmpty()) {
            continue;
        }
        nbc.getField(price);
        nbc.getField(lid);

        custem = base64.b64decode(lid.getValue());
        const char* ptr = custem.c_str();
        sz = price.getValue();

        if (sz != custem.size()) {
            elog::bug("sz:", sz, " base64 len:", custem.size());
            continue;
        }
        PushGCM(ptr, cmsg, sz);
    }
} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::onMessage
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  暂停交易了
 * ============================================
 */
void FixAccount::onMessage(const FIX44::OrderStatusRequest& message,
                           const FIX::SessionID&)
{
    FIX::ClOrdID cl0id;

    message.getFieldIfSet(cl0id);

    if (cl0id == "0") {
        GlobalMainArguments.is_suspend = true;
    }
    else {
        GlobalMainArguments.is_suspend = false;
    }
    // elog::echo("suspended ");

} /* -----  end of function FixAccount::onMessage  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::NewOrderSingle
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
std::size_t FixAccount::NewOrderSingle(Int_e id, Int_e side, Int_e qty,
                                       Int_e price, Int_e slippage, Int_e otype,
                                       std::size_t quantId,
                                       std::size_t order_time,
                                       std::size_t thread_number)
{
    FIX::OrdType ordType = convert((e2::OrdType)otype);
    FIX::ClOrdID cl0id = genClOrdID();
    FIX44::NewOrderSingle newOrderSingle(cl0id, convert((e2::Side)side),
                                         FIX::TransactTime(), ordType);

    FIX::TradeDate tradeDate;
    tradeDate.setValue(std::to_string(order_time));
    std::string symbol = "";
    if (FixPtr->_fix_symbols.count(id) == 1) {
        symbol = e2q::FixPtr->_fix_symbols.at(id).symbol;
    }
    else {
        elog::bug("fix symbole not found id:", id);
    }

    newOrderSingle.set(FIX::HandlInst('3'));
    /**
     * 下次优化为 int 值
     */
    newOrderSingle.set(genSymbol(symbol));
    newOrderSingle.set(genOrderQty(qty));
    newOrderSingle.set(tradeDate);

    FIX::ComplianceID fquantId;
    fquantId.setValue(std::to_string(quantId));
    newOrderSingle.setField(fquantId);

    // long or short order
    if (ordType == FIX::OrdType_LIMIT || ordType == FIX::OrdType_MARKET) {
        newOrderSingle.set(genPrice(price));
    }

    defHeader(newOrderSingle.getHeader());

    OrderInfo oi;
    oi.symbol = id;
    oi.side = (e2::Side)side;
    oi.qty = qty;
    oi.price = price;
    oi.stoppx = 0;
    oi.slippage = slippage;
    oi.ordtype = (e2::OrdType)otype;
    oi.stat = e2::OrdStatus::ost_New;
    oi.ticket = 0;
    oi.closeTck = 0;
    oi.openqty = 0;
    oi.trading = TradeStatus::PENDING;

    std::string key = cl0id.getValue();

    if (FixPtr->_cash._tsize > 0) {
        FixPtr->_cash.addClThread(key, thread_number);
    }

    if (FixPtr->_OrderIds.count(quantId) == 0) {
        OrderInfoMap oim;
        oim.insert({key, oi});
        FixPtr->_OrderIds.insert({quantId, oim});
    }
    else {
        FixPtr->_OrderIds[quantId].insert({key, oi});
    }
    try {
        FIX::Session::sendToTarget(newOrderSingle);
    }
    catch (FIX::SessionNotFound& s) {
        elog::bug(s.what());
    }

    return 0;
} /* -----  end of function FixAccount::NewOrderSingle  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::OrderReplaceRequest
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::OrderReplaceRequest(Int_e id, Int_e side, Int_e qty,
                                     Int_e stoppx, Int_e slippage, Int_e otype,
                                     Int_e ticket, std::size_t quantId,
                                     std::size_t order_time,
                                     std::size_t thread_number)
{
    FIX::OrdType ordType = convert((e2::OrdType)otype);
    FIX::ClOrdID cl0id = genClOrdID();

    FIX::OrigClOrdID ocid = genOrigClOrdID();
    FIX44::OrderCancelReplaceRequest ocrr(ocid, cl0id, convert((e2::Side)side),
                                          FIX::TransactTime(), ordType);

    std::string symbol = e2q::FixPtr->_fix_symbols.at(id).symbol;
    //    FIX::HandlInstCodeSet
    ocrr.set(FIX::HandlInst('3'));
    ocrr.set(genSymbol(symbol));
    ocrr.set(genOrderQty(qty));
    //    ocrr.set(convert(e2::TimeInForce::tif_day));

    FIX::ComplianceID fquantId;
    fquantId.setValue(std::to_string(quantId));
    ocrr.setField(fquantId);

    // close order
    if (ordType == FIX::OrdType_STOP || ordType == FIX::OrdType_STOP_LIMIT) {
        FIX::OrderID oid = FIX::OrderID(std::to_string(ticket));
        ocrr.setField(oid);
        ocrr.set(genStopPx(stoppx));
    }

    FIX::TradeDate tradeDate;
    tradeDate.setValue(std::to_string(order_time));
    ocrr.setField(tradeDate);

    defHeader(ocrr.getHeader());

    OrderInfo oi;
    oi.symbol = id;
    oi.side = (e2::Side)side;
    oi.qty = qty;
    oi.price = 0;
    oi.stoppx = stoppx;
    oi.slippage = slippage;
    oi.ordtype = (e2::OrdType)otype;
    oi.stat = e2::OrdStatus::ost_New;
    oi.closeTck = ticket;
    oi.ticket = 0;
    oi.openqty = qty;
    oi.trading = TradeStatus::PENDING;

    std::string key = cl0id.getValue();

    if (FixPtr->_cash._tsize > 0) {
        FixPtr->_cash.addClThread(key, thread_number);
    }
    if (FixPtr->_OrderIds.count(quantId) == 0) {
        OrderInfoMap oim;
        oim.insert({key, oi});
        FixPtr->_OrderIds.insert({quantId, oim});
    }
    else {
        FixPtr->_OrderIds[quantId].insert({key, oi});
    }

    try {
        FIX::Session::sendToTarget(ocrr);
    }
    catch (FIX::SessionNotFound& s) {
        elog::bug(s.what());
    }

    return;
} /* -----  end of function FixAccount::OrderReplaceRequest  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::defHeader
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::defHeader(FIX::Header& header)
{
    header.setField(_sender);
    header.setField(_target);
    header.setField(_begin);
} /* -----  end of function FixAccount::defHeader  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::genClOrdID
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FIX::ClOrdID FixAccount::genClOrdID()
{
    std::string val = UUidGen();
    return FIX::ClOrdID(val);
} /* -----  end of function FixAccount::genClOrdID  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::genOrigClOrdID
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FIX::OrigClOrdID FixAccount::genOrigClOrdID()
{
    std::string val = UUidGen();
    return FIX::OrigClOrdID(val);
} /* -----  end of function FixAccount::genOrigClOrdID ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::genSymbol
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FIX::Symbol FixAccount::genSymbol(std::string& sym) { return FIX::Symbol(sym); }
FIX::Symbol FixAccount::genSymbol(e2::Int_e sym)
{
    return FIX::Symbol(std::to_string(sym));
}
/* -----  end of function FixAccount::genSymbol  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::genOrderQty
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FIX::OrderQty FixAccount::genOrderQty(Int_e q)
{
    return FIX::OrderQty(q);
} /* -----  end of function FixAccount::genOrderQty  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::genPrice
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FIX::Price FixAccount::genPrice(Int_e e)
{
    return FIX::Price(e);
} /* -----  end of function FixAccount::genPrice  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::genStopPx
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
FIX::StopPx FixAccount::genStopPx(Int_e e)
{
    return FIX::StopPx(e);
} /* -----  end of function FixAccount::genStopPx  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::Init
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::Init(_Resource_ptr ptr, std::shared_ptr<BeamData> beam_data,
                      std::shared_ptr<Shuttle> shu_ptr)
{
    if (ptr == nullptr || beam_data == nullptr) {
        elog::bug("sourece ptr is nullptr!!!");
    }
    else {
        _beam_data = std::move(beam_data);
    }
    _source_ptr = ptr;
    _fq.resource(ptr, FixPtr->_offer_time);
    _beam_data->assign<FixQuote, Connect_beam>(_fq);

} /* -----  end of function FixAccount::Init  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::CallBack
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::CallBack(fixType call)
{
    _call = std::move(call);
} /* -----  end of function FixAccount::CallBack  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::wait
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::wait()
{
    int sleep_time = 2;
    int test_time = sleep_time * 5;
    int idx_number = 0;
    while (_is_end == false) {
        if (idx_number == test_time) {
            TestRequest();
            idx_number = 0;
        }
        idx_number++;
        FIX::process_sleep(sleep_time);
    }
} /* -----  end of function FixAccount::wait  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::quit
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void FixAccount::quit(const FIX::SessionID& sid)
{
    QuoteStatusReport(0);
    UpdateQuantProfit();

    for (auto it : FixPtr->_fix_symbols.snapshot()) {
        std::size_t cfiCode = it.first;
        ExitCode(cfiCode);
    }

    _is_end = true;
    elog::echo("quit");
} /* -----  end of function FixAccount::quit  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::RejectOrCancelNewOrder
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  开仓的时候，会扣掉一些资金，如果下单不成功，在这儿统一返还
 * ============================================
 */
void FixAccount::RejectOrCancelNewOrder(e2::Int_e quantId, std::string key,
                                        std::size_t ticket, e2::Int_e closetck,
                                        std::size_t thread_number, bool rc)
{
    if (key.length() == 0 || FixPtr->_OrderIds.count(quantId) == 0 ||
        FixPtr->_OrderIds[quantId].count(key) == 0) {
        elog::bug("quantId:", quantId, " ticket:", ticket);
        return;
    }
    else {
        TradeStatus tstat = TradeStatus::CANCEL;
        if (rc) {
            tstat = TradeStatus::REJECT;
        }
        FixPtr->_OrderIds[quantId][key].trading = tstat;
    }
    // 平仓直接退出就可以了
    // OrderClose 的时候，设置状态为 closeing 了，现在需要转回来
    if (closetck > 0) {
        if (FixPtr->_OrderTicket.count(closetck) == 0) {
            elog::bug("close: ", closetck, " not found!");
            return;
        }
        std::string bkey = FixPtr->_OrderTicket[closetck];
        if (FixPtr->_OrderIds[quantId].count(bkey) == 0) {
            elog::bug("key is error:", bkey, " quantId:", quantId);

            return;
        }
        FixPtr->_OrderIds[quantId][bkey].trading = TradeStatus::MARKET;
        return;
    }

    // 开仓需要退资金
    // 还没有返回 e2::OrdStatus::ost_New 状态
    if (ticket == 0) {
        e2::Int_e price = FixPtr->_OrderIds[quantId].at(key).price;
        e2::Int_e qty = FixPtr->_OrderIds[quantId].at(key).qty;

        double expenditure = e2q::FixPtr->equity(price, qty);
        e2q::FixPtr->_cash.inc_freeze(thread_number, expenditure);

        return;
    }

    // cancel 状态,正常下单，但由于超时，隔夜或者用户删除订单而退回来的
    //  如果是 reject 的话，那可能是 processOrder == false
    //  insert 订单出错
    for (auto it : e2q::FixPtr->_cash.order_cash) {
        if (ticket == it.first) {
            // elog::bug("margin:", it.second.margin);
            e2q::FixPtr->_cash.append(thread_number, it.second.margin);
            FixPtr->_cash.order_cash.erase(it.first);

            break;
        }
    }
    // elog::info("quantId:", quantId, " ticket:", ticket, " closetck:",
    // closetck,
    //           " soid:", key);
} /* -----  end of function FixAccount::RejectOrCancelNewOrder  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::ChangeTradingStatus
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  好像没有用
 * ============================================
 */
void FixAccount::ChangeTradingStatus(e2::Int_e quantId, std::string& key,
                                     double cumq)
{
    if (cumq == 0) {
        FixPtr->_OrderIds[quantId][key].trading = TradeStatus::PENDING;
    }
    else {
        if (FixPtr->_OrderIds[quantId][key].leavesqty == 0) {
            FixPtr->_OrderIds[quantId][key].trading = TradeStatus::FILLED;
        }

        FixPtr->_OrderIds[quantId][key].openqty += cumq;
    }

} /* -----  end of function FixAccount::ChangeTradingStatus  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  FixAccount::UpdateQuantProfit
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  更新数据库关于 profit 的值
 * ============================================
 */
void FixAccount::UpdateQuantProfit()
{
    std::size_t size_qid = FixPtr->_quantId.size();
    double total_cash = 0;

    if (FixPtr->_cash._tsize == 0 && size_qid > 1) {
        // 多个 quantid ,tsize == 0
        // 这个时候是不是 quantid 划分仓位的情况，就不需要写入profit 了
        // 需要采用另一种方式计算
        // 也就是多线程(不管是不是多进程)的时候，如果没有对单独 quantid
        // 分配仓位，也就是共用仓位，这个时候，就不单独计算每个 quantid
        // 的收益，这个时间收益和其实是单独一个账号的收益了

        return;
    }

    std::size_t idx = e2q::GlobalDBPtr->getId();

    e2q::Pgsql* gsql = e2q::GlobalDBPtr->ptr(idx);
    if (gsql != nullptr) {
        auto fun = [&total_cash, &size_qid, &gsql](
                       std::thread::id tid,
                       std::pair<e2::Int_e, std::size_t>
                           psecond) {  // 多模型，多仓位的情况
            total_cash = 0;
            for (auto oc : FixPtr->_cash.order_cash) {
                if (oc.second.thread_number == psecond.second) {
                    total_cash += oc.second.margin;
                    break;
                }
            }
            if (FixPtr->_cash._tsize > 0 &&
                FixPtr->_cash._thread_pos.count(psecond.second) > 0) {
                total_cash +=
                    FixPtr->_cash._thread_pos.at(psecond.second)._total_cash;
            }

            if (FixPtr->_cash._tsize == 0 && size_qid == 1) {
                // 等于 1 的时候，单个模型的情况
                total_cash += FixPtr->_cash.TotalCash(0);
            }
            gsql->update_table("analse");
            gsql->update_field("profit", total_cash, 3);
            gsql->update_condition("quantid", psecond.first);

            UpdateCommit(gsql);

            return true;

        };  // -----  end lambda  -----
        FixPtr->_quantId.for_each(fun);
    }
    e2q::GlobalDBPtr->release(idx);
} /* -----  end of function FixAccount::UpdateQuantProfit  ----- */
}  // namespace e2q
