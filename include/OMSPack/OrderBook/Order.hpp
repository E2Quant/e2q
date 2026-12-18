/*
 * =====================================================================================
 *
 *       Filename:  Order.hpp
 *
 *    Description:  Order
 *
 *        Version:  1.0
 *        Created:  2024年01月10日 14时19分13秒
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

#ifndef ORDER_INC
#define ORDER_INC
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ostream>
#include <string>

#include "E2L/E2LType.hpp"
#include "E2LScript/ExternClazz.hpp"
#include "OMSPack/foreign.hpp"
#include "Toolkit/eLog.hpp"
#include "assembler/BaseType.hpp"

#if __cplusplus >= 201703L

/* Now remove the trow */
#define throw(...)
#include <quickfix/SessionID.h>
#undef throw /* reset */
#endif
namespace e2q {

typedef struct LeItem PendType;
/*
 * ================================
 *        Class:  OrderPending
 *  Description:
 * ================================
 */
class OrderPending : public PendType {
public:
    /* =============  LIFECYCLE     =================== */
    OrderPending() {};
    OrderPending(std::size_t ticket, double price, long quantity,
                 e2::OrdType type, std::size_t mtime)
        : _ticket(ticket),
          _price(price),
          _quantity(quantity),
          _type(type),
          _time(mtime)

    {
        // 平仓的时候才会减少的
        _openQuantity = _quantity;
        // 当前的状态还有多少 qty
        _leavesQty = _quantity;
        _executedQuantity = 0;
        _avgExecutedPrice = 0;
        _lastExecutedPrice = price;
        _lastExecutedQuantity = 0;
        _trade_amount = 0;
        _isCloseOrder = false;
        _bot = false;
        _quantitative = 0;
        _long_short = false;
        _margin = 0;
        _gap = 0;
    } /* constructor */

    /* =============  ACCESSORS     =================== */
    // 这儿反馈给 撮合链表，是不是已经撮合完成了
    // 对应外API 是 bidorders.empty()
    bool volatility() { return isFilled(); }
    /* =============  MUTATORS      =================== */
    std::size_t getTicket() const { return _ticket; }
    double getLastExecutedPrice() const { return _lastExecutedPrice; }
    long getLastExecutedQuantity() const { return _lastExecutedQuantity; }
    long getOpenQuantity() const { return _openQuantity; }
    long getExecutedQuantity() const { return _executedQuantity; }
    double getAvgExecutedPrice() const { return _avgExecutedPrice; }
    long getLeavesQty() const { return _leavesQty; }
    long getGap() const { return _gap; }
    void setGap(long gap)
    {
        if (_leavesQty > 0) {
            _leavesQty -= gap;
            _quantity -= gap;
            if (_bot == 1) {
                _executedQuantity -= gap;
            }
        }
    }
    e2::OrdType getType() const { return _type; }
    std::size_t market_time() const { return _time; }
    bool isFilled() const;
    bool isClosed() const { return _openQuantity == 0; }
    void Closeed()
    {
        _leavesQty = 0;
        _quantity = _openQuantity = _executedQuantity;
    }
    double getPrice() const { return _price; }
    long getQuantity() const { return _quantity; }
    void Bot() { _bot = true; }
    bool isBot() const { return _bot; }

    void Adj(double apx) { _adjprice = apx; }
    double Adj() { return _adjprice; }
    double amount() { return _trade_amount; }
    double margin() { return _margin; }
    void Margin(double margin) { _margin = margin; }

    /**
     * reject 的时候使用，delete order
     */
    void disable()
    {
        // elog::bug("disable ticket:", _ticket);
        _quantity = _executedQuantity = _openQuantity = 0;
    }

    /**
     * 计算有多少 qty 可以撮合，在 checkorder fix application 这儿用的
     */
    long CloseOrder(long lots);

    /**
     * 撮合成功之后减去 lots 的 qty
     */
    void Lots(long lots);

    bool isCloseOrder() { return _isCloseOrder; }

    long execute(double price, long quantity);
    void shorted() { _long_short = true; }
    void cancel() { _lastExecutedQuantity = 0; }
    void qtyAtive(long qty);

    long qtyAtive() { return _quantitative; }
    void swap_fee(std::uint32_t overnight)
    {
        // 隔夜费用
        _order_swap_fee = overnight * (FinFabr->_order_swap_rate * _quantity *
                                       _price / FinFabr->_lot_and_share);
    }
    double swap_fee() { return _order_swap_fee; }
    /* =============  OPERATORS     =================== */
    bool operator<(const OrderPending& rhs) const
    {
        return _price < rhs.getPrice() ? true : false;
    }
    bool operator>(const OrderPending& rhs) const
    {
        return _price > rhs.getPrice() ? true : false;
    }

    bool operator==(const OrderPending& rhs) const
    {
        return _price == rhs.getPrice() ? true : false;
    }

    /* OrderPending& operator+=(const OrderPending& rhs) */
    /* { */
    /*     _ticket = rhs.getTicket(); */
    /*     _price = rhs.getPrice(); */
    /*     _quantity = rhs.getQuantity(); */

    /*     return *this; */
    /* }; */
    /* OrderPending& operator-=(OrderPending& closeOrder) */
    /* { */
    /*     //        OrderPending leave; */
    /*     long quantity = closeOrder.getQuantity(); */

    /*     execute(_price, quantity); */
    /*     closeOrder.execute(_price, _openQuantity); */

    /*     return *this; */
    /* }; */

    e2::Int_e value() const { return _price; }
    bool check() const { return _bot; }
    friend std::ostream& operator<<(std::ostream& ost, const OrderPending& m)
    {
        ost << " price:" << m.getPrice() << " ticket:" << m.getTicket()
            << " qty:" << m.getLeavesQty() << " fille:"
            << " bot:" << m.isBot();

        return ost;
    }
    OrderPending* next = nullptr;

protected:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */

private:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */
    std::size_t _ticket = 0;
    double _price = 0;
    double _adjprice = 0;
    double _avgExecutedPrice = 0;
    double _lastExecutedPrice = 0;

    long _quantity = 0;
    long _openQuantity = 0;
    long _leavesQty = 0;
    long _executedQuantity = 0;
    long _lastExecutedQuantity = 0;
    long _quantitative = 0;  // 定量，上游交易分批次返回来的交易量，以这个为准
    long _gap = 0;           // e2::TimeInForce::tif_immediate_or_cancel
                             // 还差多少没有撮合完成
    bool _bot = false;

    bool _isCloseOrder = false;
    // 0 = long 1 = short
    bool _long_short = false;
    e2::OrdType _type;
    // 当前一笔交易的金额
    double _margin = 0;
    // 累计成交金额
    double _trade_amount;

    std::size_t _time;  // market time

    // swap value of the currently  order.
    //
    // swap fee = (position size * swap rate * pip value) /
    // FinFabr->_lot_and_share
    //
    // Position Size: Number of lots (e.g., 1.0 for one standard
    // lot).
    // Swap Rate: The value from your MT4 Specification tab.
    // Pip Value: The standard value of one pip for your asset pair
    // (e.g., $10 per lot for EUR/USD).
    double _order_swap_fee = 0;
}; /* -----  end of class OrderPending  ----- */

struct OrderLots {
    std::uint64_t ticket;
    std::string clOrdId;
    std::string symbol;
    FIX::SessionID owner;
    e2::Side side;
    e2::OrdType type;

    long quantity;

    double price;
    double adjprice;

    long leavesQty;
    long openQuantity;
    long executedQuantity;
    double avgExecutedPrice;
    long lastExecutedQuantity;
    long gap;
    double lastExecutedPrice;
    double trade_amount;
    double margin;

    // 在这儿记录手续费
    double commission = 0;

    double order_swap_fee = 0;
    bool isFilled;
    bool isCancel;
    e2::Int_e quantId;
    std::size_t ctime;
    std::size_t otime;

    e2::Int_e TradeTicket = 0;

}; /* ----------  end of struct OrderLots  ---------- */

/*
 * ================================
 *        Class:  OrderItem
 *  Description:
 * ================================
 */
class OrderItem {
public:
    /* =============  LIFECYCLE     =================== */

    OrderItem(std::size_t ticket, const std::string& clOrdId,
              const std::string& symbol, const FIX::SessionID& owner,
              e2::Side side, e2::OrdType type, double price, long quantity,
              e2::Int_e qid, std::size_t ctime, std::size_t otime)
        : _clOrdId(clOrdId),
          _symbol(symbol),
          _owner(owner),
          _side(side),
          _type(type),
          _quantId(qid),
          _time(ctime),
          _otime(otime)
    {
        _pending = MALLOC(OrderPending, ticket, price, quantity, type, ctime);
    }
    ~OrderItem()
    {
        // elog::echo("release pending");
        RELEASE(_pending);
    }
    /* constructor */

    /* =============  ACCESSORS     =================== */

    /* =============  MUTATORS      =================== */

    const std::string& getClOrdID() const { return _clOrdId; }
    const std::string& getSymbol() const { return _symbol; }
    const FIX::SessionID& getOwner() const { return _owner; }
    e2::Side getSide() const { return _side; }
    e2::OrdType getType() const { return _type; }
    void TradeTicket(e2::Int_e t)
    {
        _TradeTicket = t;
        if (t > 0) {
            _pending->shorted();
        }
    }
    e2::Int_e getCloseTicket() { return _TradeTicket; }
    e2::Int_e getTime() { return _time; }
    e2::Int_e getOtime() { return _otime; }
    void hasMargin(double margin) { _pending->Margin(margin); }

    void qtyAtive(long qty) { _pending->qtyAtive(qty); }
    long qtyAtive() { return _pending->qtyAtive(); }

    OrderLots Lots()
    {
        OrderLots lots;
        lots.symbol = _symbol;
        lots.ticket = _pending->getTicket();
        lots.openQuantity = _pending->getOpenQuantity();
        lots.executedQuantity = _pending->getExecutedQuantity();
        lots.avgExecutedPrice = _pending->getAvgExecutedPrice();
        lots.lastExecutedQuantity = _pending->getLastExecutedQuantity();
        lots.lastExecutedPrice = NUMBERVAL(_pending->getLastExecutedPrice());
        lots.isFilled = _pending->isFilled();
        lots.quantity = _pending->getQuantity();
        lots.leavesQty = _pending->getLeavesQty();
        lots.quantId = _quantId;
        lots.price = NUMBERVAL(_pending->getPrice());
        lots.ctime = _time;
        lots.otime = _otime;
        lots.order_swap_fee = _pending->swap_fee();
        lots.margin = _pending->margin();
        lots.gap = _pending->getGap();

        lots.adjprice = NUMBERVAL(_pending->Adj());
        // elog::info("adj:", lots.adjpriceequity);
        lots.trade_amount = _pending->amount();
        lots.isCancel = false;
        if (_bot) {
            lots.clOrdId = "";
        }
        else {
            lots.clOrdId = getClOrdID();
        }
        lots.symbol = getSymbol();
        lots.owner = getOwner();
        lots.side = getSide();
        lots.type = getType();
        lots.TradeTicket = _TradeTicket;

        return lots;
    }
    void Bot()
    {
        _bot = true;
        _pending->Bot();
    }
    bool isBot() { return _bot; }
    OrderPending* Pending() { return _pending; }
    /* =============  OPERATORS     =================== */
    friend std::ostream& operator<<(std::ostream& ost, const OrderItem& m)
    {
        ost << "dd";
        /* OrderPending* p = m.next; */
        /* if (p != nullptr) { */
        /*     ost << "next:" << (*p); */
        /* } */
        return ost;
    }

protected:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */

private:
    /* =============  METHODS       =================== */

    /* =============  DATA MEMBERS  =================== */
    OrderPending* _pending = nullptr;
    std::string _clOrdId;
    std::string _symbol;
    FIX::SessionID _owner;
    e2::Side _side;
    e2::OrdType _type;
    e2::Int_e _quantId = 0;
    std::size_t _time;   // market time
    std::size_t _otime;  // order send ticket time
    e2::Int_e _TradeTicket = 0;

    bool _bot = false;

}; /* -----  end of class OrderItem  ----- */

}  // namespace e2q
#endif /* ----- #ifndef ORDER_INC  ----- */
