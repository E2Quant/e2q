/*
 * =====================================================================================
 *
 *       Filename:  Order.cpp
 *
 *    Description:  Order.cpp
 *
 *        Version:  1.0
 *        Created:  12/14/2026 10:38:50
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
#include "OMSPack/OrderBook/Order.hpp"
namespace e2q {

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  OrderPending::isFilled
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
bool OrderPending::isFilled() const
{
    // elog::info("ticket:", _ticket, " quantity:", _quantity,
    //            " execqty:", _executedQuantity, " openqty:", _openQuantity);
    return _quantity == _executedQuantity || _openQuantity == 0;
}

/* -----  end of function OrderPending::isFilled  ----- */
/*
 * ===  FUNCTION  =============================
 *
 *         Name:  OrderPending::Lots
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void OrderPending::Lots(long lots)
{
    if (lots > _openQuantity || lots == 0) {
        elog::bug("error, lots:", lots, " in ticket:", _ticket);
        _openQuantity = 0;
        return;
    }
    _openQuantity -= lots;
}
/* -----  end of function OrderPending::Lots  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  OrderPending::qtyAtive
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
void OrderPending::qtyAtive(long qty)
{
    // 外部撮合的分批次 QTY, 外部的时候使用的
    if (qty == 0) {
        _executedQuantity = 0;
        disable();
    }
    _quantitative = qty;
}
/* -----  end of function OrderPending::qtyAtive  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  OrderPending::CloseOrder
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
long OrderPending::CloseOrder(long lots)
{
    _isCloseOrder = true;
    // 分红加上来的在 match bot 的时候，也得加一下
    // long all_qty = _quantity;
    if (FinFabr->_exdr_qty.count(_ticket) == 1 &&
        FinFabr->_exdr_qty.at(_ticket) > 0) {
        _executedQuantity = _quantity =
            _quantity * (1.0 + FinFabr->_exdr_qty.at(_ticket));

        FinFabr->_exdr_qty[_ticket] = 0;
    }
    if (lots > _quantity) {
        return _quantity;
    }

    return lots;
}
/* -----  end of function OrderPending::CloseOrder  ----- */

/*
 * ===  FUNCTION  =============================
 *
 *         Name:  OrderPending::execute
 *  ->  void *
 *  Parameters:
 *  - size_t  arg
 *  Description:
 *
 * ============================================
 */
long OrderPending::execute(double price, long quantity)
{
    /**
     * ioc
     */
    long effect_qty = 0;
    long true_qty = quantity;

    double true_price = price;
#ifdef NUMBER_DECI
    true_price = NUMBERVAL(price);
#endif
    if (_long_short == false && _bot == false) {
        // 如果 是平仓就不进这儿
        // 当前的保证金和当前的价格实际可开仓的实际数量
        effect_qty = FinFabr->effectQty(true_price, _margin);

        if (effect_qty < true_qty) {
            if (FinFabr->_tif == e2::TimeInForce::tif_immediate_or_cancel) {
                // 市场订单或限价订单一旦在市场上可用，将全部或部分执行；任何未如此执行的部分将被取消。
                // 这个情况需要处理 bot 剩余的 qty
                _gap = true_qty - effect_qty;
                // elog::echo("tioc true qty:", true_qty, " gap:", _gap);
            }

            if (FinFabr->_tif == e2::TimeInForce::tif_fill_or_kill) {
                // 市价单或限价单一旦在市场上出现就将全部执行；如果不这样做，则订单将被取消。
                Closeed();
                return 0;
            }
            if (FinFabr->_tif == e2::TimeInForce::tif_day) {
                // 买入或卖出指令，如果未执行，则会在输入该指令的交易日结束时失效。
                // 先这样写，到时候再优化
                Closeed();
                return 0;
            }

            true_qty = effect_qty;

            // 接下来的保金不再购入更多的QTY了
        }
    }

    if (true_qty > _leavesQty) {
        true_qty = _leavesQty;
    }

    // 当前一笔 成交金额，为此订单的成交总金额
    double trade_amount = FinFabr->effect(true_price, (double)true_qty);
    // 开仓的时候计算
    if (_long_short == false && _bot == false) {
        if (_leavesQty > 0 && _margin < trade_amount) {
            Closeed();
        }
        else {
            _margin -= trade_amount;
        }
        // elog::bug(elog::format(
        //     "ticket:%ld, margin:%.3f, trade_amount:%.3f, true qty:%ld, "
        //     "qty:%ld",
        //     _ticket, _margin, trade_amount, true_qty, quantity));
    }
    if (_leavesQty > 0) {
        double exec_amount =
            FinFabr->effect(_avgExecutedPrice, _executedQuantity);

        if (true_qty > 0 && _executedQuantity > 0 &&
            FinFabr->_lot_and_share > 0) {
            _avgExecutedPrice = ((trade_amount + exec_amount) /
                                 (double)(true_qty + _executedQuantity)) /
                                FinFabr->_lot_and_share;
        }
        else {
            _avgExecutedPrice = 0;
        }

        _leavesQty -= true_qty;
        _executedQuantity += true_qty;
        _lastExecutedPrice = price;
        _lastExecutedQuantity = true_qty;
        _trade_amount += trade_amount;
    }

    return quantity;
} /* -----  end of function OrderPending::execute  ----- */
}  // namespace e2q
