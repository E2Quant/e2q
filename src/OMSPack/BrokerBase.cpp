/*
 * =====================================================================================
 *
 *       Filename:  BrokerBase.cpp
 *
 *    Description:  BrokerBase
 *
 *        Version:  1.0
 *        Created:  2024年09月02日 15时35分23秒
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
#include "OMSPack/BrokerBase.hpp"

#include <cstdlib>
#include <string>

#include "E2L/E2LType.hpp"
#include "E2LScript/ExternClazz.hpp"
#include "Toolkit/Norm.hpp"
#include "Toolkit/Util.hpp"
#include "Toolkit/UtilTime.hpp"
#include "Toolkit/eLog.hpp"
namespace e2q {

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::Debug
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void BrokerBase::Debug()
{
    for (auto it : _traders) {
        std::string id = it.first.getTargetCompID().getValue();
        std::string cont = elog::format("%.2f", it.second.total_cash);
        elog::info("sid:", id, " total:", cont);

        for (auto ze : it.second.order_cash) {
            cont = elog::format("report: %d, equity:%.2f, margin: %.2f",
                                ze.second.report, ze.second.equity,

                                ze.second.margin);
            elog::info("ticket:", ze.first, " margin:", cont);
        }
    }
} /* -----  end of function BrokerBase::Debug  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::DealCommission
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  支持双向扣手续费
 * ============================================
 */
void BrokerBase::DealCommission(const FIX::SessionID& sid, std::size_t ticket,
                                double dc)
{
    if (dc == 0) {
        // 不需要扣
        return;
    }

    if (_traders.count(sid) == 0 ||
        _traders.at(sid).order_cash.count(ticket) == 0) {
        elog::bug("sid:", sid.getTargetCompID().getValue(),
                  " order not found ticket:", ticket);
        return;
    }

    double balance = 0;
    double credit = 0;
    const char fmt[] =
        "(SELECT id FROM fixsession WHERE targetcompid = '%s' "
        "LIMIT 1)";

    std::string sessionid =
        elog::format(fmt, sid.getTargetCompID().getString().c_str());

    std::string ticket_to_id = elog::format(
        "(select id from trades where ticket='%zu'  limit 1)", ticket);

    std::string ctime_sql = elog::format(
        "(select ctime from trades where ticket='%zu'  limit 1)", ticket);

    {
        BasicLock _lock(_BMute);

        if (_traders.at(sid).total_cash < dc) {
            elog::bug("sid:", sid.getTargetCompID().getValue(),
                      " total cash:", _traders.at(sid).total_cash, "  < ", dc);

            return;
        }
        _traders.at(sid).total_cash -= dc;
        if (_traders.at(sid).total_cash < 0) {
            elog::info("total_cash :", _traders.at(sid).total_cash);
        }
        FinFabr->_all_total_cash -= dc;

        balance = _traders.at(sid).total_cash;

        for (auto it : _traders.at(sid).order_cash) {
            if (it.second.report || it.second.margin == 0) {
                continue;
            }
            credit += it.second.margin;
        }
    }

    std::size_t idx = GlobalDBPtr->getId();
    Pgsql* gsql = GlobalDBPtr->ptr(idx);
    if (gsql == nullptr) {
        GlobalDBPtr->release(idx);
        elog::bug("pgsql is null, idx:", idx);
        return;
    }

    credit += balance;

    gsql->insert_table("trade_report");
    gsql->insert_field("ticket", ticket_to_id);
    gsql->insert_field("sessionid", sessionid);
    gsql->insert_field("balance", balance, 3);
    gsql->insert_field("margin", 0, 3);
    gsql->insert_field("profit", (0.0 - dc), 3);
    gsql->insert_field("side", 4);
    gsql->insert_field("credit", credit, 3);
    gsql->insert_field("ctime", ctime_sql);
    InsertCommit(gsql);

    // 扣除佣金
    gsql->update_table("account");
    std::string inc = " balance - " + std::to_string(dc);
    gsql->update_field("balance", inc);

    gsql->update_condition("sessionid", sessionid);
    UpdateCommit(gsql);

    GlobalDBPtr->release(idx);
} /* -----  end of function BrokerBase::DealCommission  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::Equity
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  获取当前冻结的 equity
 * ============================================
 */
double BrokerBase::Equity(const FIX::SessionID& sid, std::size_t ticket,
                          const char status)
{
    double ret = 0;
    if (FinFabr->_sim == e2::SettleInstMode::_observer) {
        return 0;
    }
    if (_traders.count(sid) == 0) {
        return 0;
    }
    if (_traders.at(sid).order_cash.count(ticket) == 0) {
        return 0;
    }

    if (status == FIX::OrdStatus_NEW || status == FIX::OrdStatus_CANCELED) {
        ret = _traders.at(sid).order_cash.at(ticket).margin;
        if (ret == 0) {
            ret = _traders.at(sid).order_cash.at(ticket).equity;
        }
    }
    else {
        ret = _traders.at(sid).order_cash.at(ticket).equity;
    }
    return ret;
} /* -----  end of function BrokerBase::Equity  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::SettlInst
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  结算当前一笔 ticket
 *  如果是开仓成功，计算准确需要的费用
 *  如果是平仓成功，计算所得
 * ============================================
 */
void BrokerBase::SettlInst(OrderLots& lots)
{
    const FIX::SessionID& sid = lots.owner;
    std::size_t ticket = lots.ticket;
    double price = lots.lastExecutedPrice;
    // long qty = lots.lastExecutedQuantity;
    bool isClose = lots.TradeTicket != 0;

    double margin = 0;

    if (FinFabr->_sim == e2::SettleInstMode::_observer) {
        return;
    }
    if (_traders.count(sid) == 0) {
        return;
    }

    double neet_equity = 0;
    char status =
        lots.isFilled ? FIX::OrdStatus_FILLED : FIX::OrdStatus_PARTIALLY_FILLED;

    BasicLock _lock(_BMute);

    if (isClose) {
        neet_equity = lots.trade_amount;
        if (_traders.at(sid).order_cash.count(ticket) == 0) {
            TraderData_t dtt;
            dtt.adj_price = lots.adjprice;
            dtt.margin = 0;
            dtt.equity = neet_equity;
            dtt.qty = lots.quantity;
            dtt.report = false;
            _traders.at(sid).order_cash.insert({ticket, dtt});
        }
        else {
            _traders.at(sid).order_cash.at(ticket).equity = neet_equity;
        }
        if (status == FIX::OrdStatus_FILLED) {
            neet_equity = _traders.at(sid).order_cash.at(ticket).equity;
            _traders.at(sid).total_cash += neet_equity;
            if (_traders.at(sid).total_cash < 0) {
                elog::info("total_cash :", _traders.at(sid).total_cash);
            }

            FinFabr->_all_total_cash += neet_equity;

            if (_traders.at(sid).order_cash.count(lots.TradeTicket) == 1) {
                margin =
                    _traders.at(sid).order_cash.at(lots.TradeTicket).equity;
                FinFabr->_all_margin -= margin;
            }
            else {
                elog::bug("bug close ticket:", lots.TradeTicket);
            }
        }
    }
    else {
        if (_traders.at(sid).order_cash.count(ticket) == 0) {
            return;
        }

        _traders.at(sid).order_cash.at(ticket).equity = lots.trade_amount;

        if (status == FIX::OrdStatus_FILLED) {
            _traders.at(sid).order_cash.at(ticket).adj_price = lots.adjprice;

            neet_equity = _traders.at(sid).order_cash.at(ticket).equity;
            margin = _traders.at(sid).order_cash.at(ticket).margin;

            if (FinFabr->_tif == e2::TimeInForce::tif_day) {
                if (neet_equity > margin) {
                    std::string cont = elog::format(
                        " price: %.2f, margin: %.2f,neet equity:%.2f", price,
                        margin, neet_equity);
                    elog::bug(" settl error ticket:", ticket, cont,
                              " qty:", lots.gap);
                    return;
                }
            }
            if (neet_equity > margin) {
                std::string cont = elog::format(
                    " price: %.2f, margin: %.2f,neet equity:%.2f, lots amount: "
                    "%.2f margin:%.2f",
                    price, margin, neet_equity, lots.trade_amount, lots.margin);
                elog::bug(" settl error ticket:", ticket, cont,
                          " qty:", lots.gap);
            }

            _traders.at(sid).order_cash.at(ticket).margin = neet_equity;

            _traders.at(sid).total_cash += (margin - neet_equity);
            if (_traders.at(sid).total_cash < 0) {
                elog::info("total_cash :", _traders.at(sid).total_cash,
                           " ticket:", ticket, " margin:", margin,
                           " neet:", neet_equity);
            }

            FinFabr->_all_total_cash += (margin - neet_equity);
            FinFabr->_all_margin -= (margin - neet_equity);
        }
    }

    if (lots.leavesQty == 0) {
        trade_report(lots);
    }
} /* -----  end of function BrokerBase::SettlInst  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::freeMargin
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  订单出问题释放冻结
 * ============================================
 */
void BrokerBase::freeMargin(const FIX::SessionID& sid, std::size_t ticket,
                            double margin)
{
    if (FinFabr->_sim == e2::SettleInstMode::_observer) {
        return;
    }
    if (_traders.count(sid) == 0 ||
        _traders.at(sid).order_cash.count(ticket) == 0) {
        return;
    }

    BasicLock _lock(_BMute);

    if (margin == 0) {
        double _margin = _traders.at(sid).order_cash.at(ticket).margin;
        _traders.at(sid).order_cash.at(ticket) = {0, 0};

        _traders.at(sid).total_cash += _margin;
        if (_traders.at(sid).total_cash < 0) {
            elog::info("total_cash :", _traders.at(sid).total_cash);
        }

        FinFabr->_all_total_cash += _margin;
        FinFabr->_all_margin -= _margin;

        return;
    }

    if (_traders.at(sid).order_cash.at(ticket).margin >= margin) {
        _traders.at(sid).order_cash.at(ticket).margin -= margin;

        _traders.at(sid).total_cash += margin;
        if (_traders.at(sid).total_cash < 0) {
            elog::info("total_cash :", _traders.at(sid).total_cash);
        }

        FinFabr->_all_total_cash += margin;
        FinFabr->_all_margin -= margin;
    }
    else {
        elog::bug("free bug ticket:", ticket, " margin:", margin);
    }

} /* -----  end of function BrokerBase::freeMargin  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::Margin
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void BrokerBase::Margin(const FIX::SessionID& sid, std::size_t ticket,
                        double margin, long qty)
{
    //  bool ret = false;
    if (FinFabr->_sim == e2::SettleInstMode::_observer) {
        return;
    }
    if (_traders.count(sid) == 0 || margin <= 0) {
        return;
    }

    BasicLock _lock(_BMute);

    if (_traders.at(sid).total_cash < margin) {
        std::string fmt =
            elog::format("total: %.2f, margin:%.2f,  ticket:%ld",
                         _traders.at(sid).total_cash, margin, ticket);
        elog::bug(fmt);
        return;
    }
    if (_traders.at(sid).order_cash.count(ticket) == 1) {
        _traders.at(sid).order_cash.at(ticket).margin += margin;
    }
    else {
        TraderData_t dtt;
        dtt.adj_price = 0;
        dtt.margin = margin;
        dtt.equity = 0;
        dtt.qty = qty;
        dtt.report = false;
        _traders.at(sid).order_cash.insert({ticket, dtt});
    }

    _traders.at(sid).total_cash -= margin;

    if (_traders.at(sid).total_cash < 0) {
        elog::info("total_cash :", _traders.at(sid).total_cash);
    }

    FinFabr->_all_total_cash -= margin;
    FinFabr->_all_margin += margin;
    // ret = true;
    // return ret;
} /* -----  end of function BrokerBase::Margin  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::CheckMargin
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *  保证金计算 = Lots *  LastPrice * ( 1 + MarginRate )
 * ============================================
 */
double BrokerBase::CheckMargin(const FIX::SessionID& id, double price, long qty)
{
    /**
     * 如果不是观察模式就需要检查是否有足够的资产下单
     */
    if (FinFabr->_sim == e2::SettleInstMode::_observer) {
        return 0;
    }
    if (_traders.count(id) == 0) {
        elog::bug("sid:", id.getTargetCompID().getValue());
        return 0;
    }

    double margin = FinFabr->equity(price, qty);

    BasicLock _lock(_BMute);

    if (_traders.at(id).total_cash < margin) {
        std::string erro =
            elog::format("total_cash %.3f  margin: %.3f price:%.3f,  qty:%ld",
                         _traders.at(id).total_cash, margin, price, qty);
        elog::bug(erro);
        margin = -1;
    }
    return margin;
} /* -----  end of function BrokerBase::CheckMargin  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::traders
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *   balance 的变动
 * ============================================
 */
double BrokerBase::traders(const FIX::SessionID& id, double cash)
{
    char* field = nullptr;
    char* val = nullptr;
    std::size_t idx = GlobalDBPtr->getId();
    Pgsql* gsql = GlobalDBPtr->ptr(idx);
    if (gsql == nullptr) {
        GlobalDBPtr->release(idx);
        elog::bug("pgsql is null, idx:", idx);
        return 0;
    }
    int fix_id = 0;

    BasicLock _lock(_BMute);

    if (_traders.count(id) > 0) {
        // 回测中增加资金
        _traders.at(id).total_cash += cash;
        fix_id = _traders.at(id).fix_id;

        // elog::echo("total_cash:", _traders.at(id).total_cash);

        gsql->update_table("account");
        std::string inc = " balance + " + std::to_string(cash);
        gsql->update_field("balance", inc);

        inc = " credit + " + std::to_string(cash);
        gsql->update_field("credit", inc);
        gsql->update_condition("id", fix_id);
        UpdateCommit(gsql);

        FinFabr->_all_total_cash += cash;
    }
    else {
        // 初始化资金
        std::string compid = id.getTargetCompID().getValue();

        std::string sql = elog::format(
            "SELECT id from fixsession WHERE targetcompid='%s' LIMIT 1; ",
            compid.c_str());

        bool r = SelectSQL(gsql, sql);

        if (r && gsql->tuple_size() > 0) {
            gsql->OneHead(&field, &val);
            fix_id = parse_int(val);
        }

        if (fix_id == 0) {
            elog::bug("fix_id == 0!");
            GlobalDBPtr->release(idx);
            return 0;
        }

        TraderInfo ti;
        ti.fix_id = fix_id;
        ti.total_cash = cash;

        sql = elog::format(
            "SELECT credit FROM account WHERE sessionid= %d LIMIT 1 ;", fix_id);

        r = SelectSQL(gsql, sql);

        if (r && gsql->tuple_size() > 0) {
            // 使用已存在的账号来交易
            gsql->OneHead(&field, &val);
            ti.total_cash = parse_int(val);
        }
        else {
            UtilTime ut;
            gsql->insert_table("account");
            gsql->insert_field("sessionid", fix_id);
            gsql->insert_field("balance", cash);
            gsql->insert_field("credit", cash);
            gsql->insert_field("verid", FinFabr->_QuantVerId);
            gsql->insert_field("ctime", ut.time());
            InsertCommit(gsql);

            FinFabr->_all_total_cash += cash;
            FinFabr->_all_margin = 0;
        }

        sql = elog::format(
            "UPDATE fixsession SET login=1 WHERE id = %d AND login = 0 ;",
            fix_id);

        //        elog::echo(sql);
        gsql->update_sql(sql);
        UpdateCommit(gsql);

        _traders.insert({id, ti});
    }

    GlobalDBPtr->release(idx);

    return _traders.at(id).total_cash;
} /* -----  end of function BrokerBase::traders  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::trade_report
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void BrokerBase::trade_report(OrderLots& lots)
{
    const FIX::SessionID& sid = lots.owner;
    std::size_t ticket = lots.ticket;

    double margin = 0;
    double balance = 0;
    double profit = 0;
    double credit = 0;
    bool isClose = lots.TradeTicket != 0;
    int side = e2::Side::os_Buy;
    if (_traders.count(sid) == 0 ||
        _traders.at(sid).order_cash.count(ticket) == 0) {
        elog::bug("trader not found sid or not found ticket:", ticket);
        return;
    }
    // 记录单个 quantid 的 margin
    margin = _traders.at(sid).order_cash.at(ticket).equity;
    // elog::info("margin:", _traders.at(sid).order_cash.at(ticket).margin);

    if (isClose) {
        side = e2::Side::os_Sell;
        margin = 0;

        _traders.at(sid).order_cash.at(lots.TradeTicket).report = true;
        profit = _traders.at(sid).order_cash.at(ticket).equity;
    }

    if (_traders.at(sid).order_cash.count(ticket) == 0) {
        return;
    }

    balance = _traders.at(sid).total_cash;
    const char fmt[] =
        "(SELECT id FROM fixsession WHERE targetcompid = '%s' LIMIT 1)";

    std::string sessionid =
        elog::format(fmt, sid.getTargetCompID().getString().c_str());

    std::string ticket_to_id = elog::format(
        "(select id from trades where ticket='%ld'  limit 1)", ticket);

    // 在数据库是记录当前所有 ticket 加起来的 balace
    for (auto it : _traders.at(sid).order_cash) {
        if (it.second.report || it.second.margin == 0) {
            continue;
        }
        credit += it.second.margin;
    }
    credit += balance;
    std::size_t idx = GlobalDBPtr->getId();
    Pgsql* pgsql = GlobalDBPtr->ptr(idx);

    if (pgsql == nullptr) {
        GlobalDBPtr->release(idx);
        elog::bug("pg idx is nullptr, idx:", idx);
        return;
    }
    pgsql->insert_table("trade_report");
    pgsql->insert_field("ticket", ticket_to_id);
    pgsql->insert_field("sessionid", sessionid);
    pgsql->insert_field("balance", balance, 3);
    pgsql->insert_field("margin", margin, 3);
    pgsql->insert_field("profit", profit, 3);
    pgsql->insert_field("side", side);
    pgsql->insert_field("credit", credit, 3);
    pgsql->insert_field("ctime", lots.ctime);
    InsertCommit(pgsql);

    pgsql->update_table("account");
    pgsql->update_field("balance", balance, 3);
    pgsql->update_field("credit", credit, 3);

    if (side == e2::Side::os_Buy) {
        std::string inc = " margin + " + std::to_string(margin);
        pgsql->update_field("margin", inc);
    }
    else {
        margin = _traders.at(sid).order_cash.at(lots.TradeTicket).equity;
        std::string inc = " margin - " + std::to_string(margin);
        pgsql->update_field("margin", inc);
    }

    pgsql->update_condition("sessionid", sessionid);
    UpdateCommit(pgsql);

    GlobalDBPtr->release(idx);

} /* -----  end of function BrokerBase::trade_report  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::AddExdrCash
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void BrokerBase::AddExdrCash(SeqType ticket, double cash, std::size_t ctime)
{
    BasicLock _lock(_BMute);

    std::size_t idx = GlobalDBPtr->getId();
    Pgsql* pgsql = GlobalDBPtr->ptr(idx);
    double credit = 0;
    for (auto it : _traders) {
        if (it.second.order_cash.count(ticket) == 1) {
            double all_cash =
                FinFabr->exdr_cash(it.second.order_cash.at(ticket).qty, cash);

            _traders.at(it.first).total_cash += all_cash;
            if (_traders.at(it.first).total_cash < 0) {
                elog::info("total_cash :", _traders.at(it.first).total_cash);
            }

            FinFabr->_all_total_cash += all_cash;

            if (pgsql != nullptr) {
                const char fmt[] =
                    "(SELECT id FROM fixsession WHERE targetcompid = '%s' "
                    "LIMIT 1)";

                std::string sessionid = elog::format(
                    fmt, it.first.getTargetCompID().getString().c_str());

                std::string ticket_to_id = elog::format(
                    "(select id from trades where ticket='%ld'  "
                    "limit 1)",
                    (std::size_t)ticket);
                credit = _traders.at(it.first).total_cash;

                for (auto itc : it.second.order_cash) {
                    if (itc.second.report || itc.second.margin == 0) {
                        continue;
                    }
                    credit += itc.second.margin;
                }
                pgsql->insert_table("trade_report");
                pgsql->insert_field("ticket", ticket_to_id);
                pgsql->insert_field("sessionid", sessionid);
                pgsql->insert_field("balance", _traders.at(it.first).total_cash,
                                    3);
                pgsql->insert_field("margin", 0);
                pgsql->insert_field("profit", all_cash, 3);
                pgsql->insert_field("side", 3);
                pgsql->insert_field("credit", credit, 3);
                pgsql->insert_field("ctime", ctime);
                InsertCommit(pgsql);

                // 现金分红
                pgsql->update_table("account");
                std::string inc = " balance + " + std::to_string(all_cash);
                pgsql->update_field("balance", inc);
                pgsql->update_field("credit", credit, 3);

                pgsql->update_condition("sessionid", sessionid);
                UpdateCommit(pgsql);
            }

            break;
        }
    }
    GlobalDBPtr->release(idx);

} /* -----  end of function BrokerBase::AddExdrCash  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::AddExdrQty
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void BrokerBase::AddExdrQty(SeqType cfi, SeqType ticket, double qty,
                            std::size_t ctime)
{
    BasicLock _lock(_BMute);
    std::size_t idx = GlobalDBPtr->getId();
    Pgsql* gsql = GlobalDBPtr->ptr(idx);
    if (gsql == nullptr) {
        GlobalDBPtr->release(idx);
        elog::bug("error in ticket:", ticket, " qty:", qty);
        return;
    }

    if (FinFabr->_exdr_qty.count(ticket) == 0) {
        FinFabr->_exdr_qty.insert({ticket, qty});
    }
    else {
        FinFabr->_exdr_qty[ticket] += qty;
    }

    gsql->update_table("trades");

    std::string incqty = " openqty * (1.0 + " + std::to_string(qty) + ")";
    gsql->update_field("openqty", incqty);

    gsql->update_condition("ticket", ticket);
    gsql->update_condition("stat", (int)e2::OrdStatus::ost_Filled);
    UpdateCommit(gsql);

    GlobalDBPtr->release(idx);

} /* -----  end of function BrokerBase::AddExdrQty  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  BrokerBase::CloseSession
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void BrokerBase::CloseSession(const FIX::SessionID& sid)
{
    std::string compid = sid.getTargetCompID().getValue();

    std::string sql =
        elog::format("UPDATE fixsession SET login=0 WHERE targetcompid = '%s' ",
                     compid.c_str());

    std::size_t idx = GlobalDBPtr->getId();
    Pgsql* gsql = GlobalDBPtr->ptr(idx);

    if (gsql != nullptr) {
        gsql->update_sql(sql);
        UpdateCommit(gsql);
    }

    GlobalDBPtr->release(idx);

    BasicLock _lock(_BMute);

    if (_traders.count(sid) == 1) {
        _traders.erase(sid);
    }

} /* -----  end of function BrokerBase::CloseSession  ----- */
}  // namespace e2q
