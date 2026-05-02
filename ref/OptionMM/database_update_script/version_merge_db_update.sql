-- ***************************************************************************
-- RISKCONTROLLERPARAMETERS
-- 执行指令
alter table RISKCONTROLLERPARAMETERS add column net_position_limit NUMERIC default 0 not null;


-- ***************************************************************************
-- VOLATILITYCURVE
-- 执行指令

alter table VOLATILITYCURVE add column parameters_old TEXT;


-- ***************************************************************************
-- TRADES表 数据库更新
-- 执行指令

-- 得现在TRADES中添加trade_day字段
-- 然后把这个字段设置一个默认值

alter table Trades add column trade_day TEXT;

-- 设置trade_day的值

UPDATE Trades set trade_day = date('now');

alter table TRADES rename to TRADES_temp;

-- 合成

CREATE TABLE TRADES
(
    tradeid      TEXT not null,
    instrumentid TEXT not null,
    bsflag       TEXT not null,
    volume       NUMERIC not null,
    price        NUMERIC not null,
    -- base_price   NUMERIC default 0,
    tradedtime   TEXT not null,
    createdtime  TEXT not null,
    changedtime  TEXT not null,
    comments     TEXT,
    portfolioid  TEXT not null,
    orderidref   TEXT not null,
    isdeleted    TEXT not null,
    status       TEXT not null,
    strategyid   TEXT not null,
    ocflag       TEXT default 0 not null,
    -- baseprice    NUMERIC default 0,
    -- volatility   NUMERIC default 0,
    delta        NUMERIC default 0,
    vega         NUMERIC default 0,
    -- tradedvolatility        NUMERIC default 0,
    -- theoreticalprice        NUMERIC default 0,
    -- theoreticalpricetrade   NUMERIC default 0,
    basisquote   NUMERIC default 0,
    basistrade   NUMERIC default 0,
    -- 纯新增
    trade_day  TEXT not null,
    exchange_trade_id TEXT,
    -- 改名
    base_price_quote NUMERIC default 0,
    base_price_trade NUMERIC default 0,
    volatility_quote NUMERIC default 0,
    volatility_trade NUMERIC default 0,
    theoretical_price_quote NUMERIC default 0,
    theoretical_price_trade NUMERIC default 0,
    PRIMARY KEY (trade_day, tradeid)
);

--从TRADES_temp拷贝数据到trades
INSERT INTO trades (tradeid, instrumentid, bsflag, volume, price, tradedtime, createdtime, changedtime,comments,portfolioid,orderidref,isdeleted,status,strategyid,ocflag,delta,vega,basisquote,basistrade,trade_day,base_price_quote,base_price_trade,volatility_quote,volatility_trade,theoretical_price_quote,theoretical_price_trade) SELECT tradeid, instrumentid, bsflag, volume, price, tradedtime, createdtime, changedtime,comments,portfolioid,orderidref,isdeleted,status,strategyid,ocflag,delta,vega,basisquote,basistrade,trade_day,baseprice,base_price,volatility,tradedvolatility,theoreticalprice,theoreticalpricetrade from TRADES_temp;

-- 删除备份表
drop table TRADES_temp;

-- ***************************************************************************
-- INSTRUMENT 表 数据库更新
-- 执行指令
alter table INSTRUMENT rename to INSTRUMENT_temp;

-- 创建新的表
CREATE TABLE INSTRUMENT
(
    instrumentid             TEXT not null,
    instrumentname           TEXT,
    expirydate               NUMERIC not null,
    kind                     TEXT,
    strike                   NUMERIC,
    multiplier               NUMERIC not null,
    underlyingid             TEXT,
    updatetime               TEXT not null,
    longposition             NUMERIC,
    precloseprice            NUMERIC not null,
    mintick                  NUMERIC not null,
    strategyid               NUMERIC,
    exchangeid               NUMERIC not null,
    platformid               NUMERIC not null,
    shortposition            NUMERIC,
    presettleprice           NUMERIC,
    bidsidetradesallowed     TEXT,
    asksidetradesallowed     TEXT,
    bidsidetradesautoclearallowed     TEXT,
    asksidetradesautoclearallowed     TEXT,
    sensitivity              TEXT,
    lots                     TEXT,
    pricesuggestor           TEXT,
    volatilitybidspread      TEXT,
    volatilityaskspread      TEXT,
    basebidspread            TEXT,
    baseaskspread            TEXT,
    theoreticalvolatility    NUMERIC,
    offsetadjustment         NUMERIC,
    volatilityadjustment     NUMERIC,
    bidoffset                NUMERIC,
    askoffset                NUMERIC,
    baseinstrumentid         TEXT,
    isdeleted                TEXT default 'Y' not null,
    upperlimit               NUMERIC,
    lowerlimit               NUMERIC,
    todaylongnetopen         NUMERIC default 0 not null,
    todayshortnetopen        NUMERIC default 0 not null,
    maxretries               TEXT,
    btflag                   TEXT,
    atflag                   TEXT,
    pricingmodel             NUMERIC default 0,
    baseinstrumentmultiplier NUMERIC default 1 not null,
    yieldcurveid             NUMERIC default 0 not null,
    instrumenttype           NUMERIC default 0 not null,
    consolidator             NUMERIC default 0 not null,
    childinstruments         TEXT,
    minvolume                NUMERIC default 0 not null,
    isresponding             NUMERIC default 0 not null,
    obligatedresponsesec     NUMERIC,
    maxresponsedelaysec                  NUMERIC,
    totalcancelcount                             NUMERIC,
    maxtotalcancelcount      NUMERIC,
    totalsendcancelcount         NUMERIC,
    selfordersentvolumetoday NUMERIC,
    statistictradingday                  NUMERIC,
    obligationfullfilcount       NUMERIC,
    obligationcheckcount           NUMERIC,
    target_position NUMERIC default 0,
    r                                                TEXT,
    fair_s0         DOUBLE  default 0,
    hedgevolatility NUMERIC default 0,
    isexcludefromcurvefitting NUMERIC default 0 not null,
    refinstrumentid         TEXT, 
    -- netvolumetraded numeric default 0,
    hit_flag NUMERIC default 0 not null,
    hit_lots NUMERIC default 0 not null,
    baseoffset              NUMERIC default 0,
    -- 权益新增的字段
    net_volume_traded NUMERIC default 0,
    instrument_group         TEXT,

    PRIMARY KEY (instrumentid, exchangeid, platformid)
);

-- 从 INSTRUMENT_temp 中拷贝数据到 INSTRUMENT

INSERT INTO instrument (instrumentId, instrumentname, expirydate, kind, strike, multiplier, underlyingid, updatetime, longposition, precloseprice, minTick, strategyId, exchangeId, shortposition, presettleprice, bidsidetradesallowed, asksidetradesallowed, sensitivity, lots, pricesuggestor, volatilitybidspread, volatilityaskspread, basebidspread, baseaskspread, theoreticalvolatility, offsetadjustment, volatilityadjustment, bidoffset, askoffset, baseinstrumentid, instrumenttype, consolidator, childinstruments, isdeleted, platformid,minvolume, isresponding, obligatedresponsesec, maxresponsedelaysec, totalcancelcount, maxtotalcancelcount, bidsidetradesautoclearallowed, asksidetradesautoclearallowed, totalsendcancelcount, selfordersentvolumetoday, statistictradingday, obligationfullfilcount, obligationcheckcount,target_position, r,fair_s0,hedgevolatility, net_volume_traded, isexcludefromcurvefitting, refinstrumentid, upperlimit, lowerlimit, todaylongnetopen, todayshortnetopen, maxretries, btflag, atflag, pricingmodel, baseinstrumentmultiplier, yieldcurveid) SELECT instrumentId, instrumentname, expirydate, kind, strike, multiplier, underlyingid, updatetime, longposition, precloseprice, minTick, strategyId, exchangeId, shortposition, presettleprice, bidsidetradesallowed, asksidetradesallowed, sensitivity, lots, pricesuggestor, volatilitybidspread, volatilityaskspread, basebidspread, baseaskspread, theoreticalvolatility, offsetadjustment, volatilityadjustment, bidoffset, askoffset, baseinstrumentid, instrumenttype, consolidator, childinstruments, isdeleted, platformid,minvolume, isresponding, obligatedresponsesec, maxresponsedelaysec, totalcancelcount, maxtotalcancelcount, bidsidetradesautoclearallowed, asksidetradesautoclearallowed, totalsendcancelcount, selfordersentvolumetoday, statistictradingday, obligationfullfilcount, obligationcheckcount,target_position, r,fair_s0,hedgevolatility,netvolumetraded, isexcludefromcurvefitting, refinstrumentid, upperlimit, lowerlimit, todaylongnetopen, todayshortnetopen, maxretries, btflag, atflag, pricingmodel, baseinstrumentmultiplier, yieldcurveid FROM INSTRUMENT_temp;

-- 删除备份表
drop table INSTRUMENT_temp;

-- ***************************************************************************
-- Risk 表 数据库更新

-- 执行指令

-- RISK表备份
alter table RISK rename to RISK_temp;

--创建新表


CREATE TABLE RISK
(
    instrumentid           TEXT not null,
    portfolioid            TEXT not null,
    exchangeid             TEXT not null,
    longposition           NUMERIC not null,
    skewcashdelta          NUMERIC not null,
    skewcashgamma          NUMERIC not null,
    vega                   NUMERIC not null,
    theta                  NUMERIC not null,
    slope                  NUMERIC not null,
    updatetime             TEXT not null,
    shortposition          NUMERIC not null,
    marketpositionpnl      NUMERIC not null,
    markettradingpnl       NUMERIC not null,
    theoreticalpositionpnl NUMERIC not null,
    theoreticaltradingpnl  NUMERIC not null,
    theoreticalvolatility  NUMERIC not null,
    theoreticalprice       NUMERIC not null,
    theoreticalbaseprice   NUMERIC not null,
    averagebuyprice        NUMERIC default 0 not null,
    averagesellprice       NUMERIC default 0 not null,
    resettime              TEXT default '1900-01-01 00:00:00',
    marketprice            NUMERIC default 0 not null,
    theoreticalbeforeresetpositionpnl NUMERIC default 0 not null,
    theoreticalafterresettradingpnl   NUMERIC default 0 not null,
    vanna                              NUMERIC default 0 not null,
    vomma                              NUMERIC default 0 not null,
    charm                              NUMERIC default 0 not null,
    veta                               NUMERIC default 0 not null,
    rho                                        NUMERIC default 0 not null,
    color                              NUMERIC default 0 not null,
    delta_position_changed NUMERIC default 0 not null,
    delta_invested_changed NUMERIC default 0 not null,
    basis_position_changed NUMERIC default 0 not null,
    basis_invested_changed NUMERIC default 0 not null,
    vega_position_changed  NUMERIC default 0 not null,
    vega_invested_changed  NUMERIC default 0 not null,
    day_spread_result      NUMERIC default 0 not null,
    delta_at_reset         NUMERIC default 0 not null,
    basis_delta_at_reset   NUMERIC default 0 not null,
    gamma_at_reset         NUMERIC default 0 not null,
    theta_at_reset         NUMERIC default 0 not null,
    vega_at_reset          NUMERIC default 0 not null,
    basis_at_reset         NUMERIC default 0 not null,
    volatility_at_reset    NUMERIC default 0 not null,
    base_price_at_reset NUMERIC,
    time_to_expiry_at_reset NUMERIC,
    long_position_changed NUMERIC NOT NULL,
    short_position_changed NUMERIC NOT NULL,
    long_invested NUMERIC default 0 NOT NULL,
    short_invested NUMERIC default 0 NOT NULL,
    long_invested_changed NUMERIC default 0 NOT NULL,
    short_invested_changed NUMERIC default 0 NOT NULL,
    market_value_at_reset NUMERIC default 0 NOT NULL,
    theoretical_value_at_reset NUMERIC default 0 NOT NULL,
    rho_at_reset NUMERIC default 0 NOT NULL,
    shadowdelta_at_reset NUMERIC default 0 NOT NULL,
    PRIMARY KEY (instrumentid, portfolioid, exchangeid)
);

-- 从临时表拷贝数据到新建表
INSERT INTO RISK (instrumentid, portfolioid, exchangeid, longposition, skewcashdelta, skewcashgamma, vega, theta, slope, updatetime, shortposition, marketpositionpnl, markettradingpnl, theoreticalpositionpnl, theoreticaltradingpnl,theoreticalvolatility, theoreticalprice, theoreticalbaseprice, averagebuyprice, averagesellprice, long_position_changed, short_position_changed, resettime, marketprice, theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl, vanna, vomma, charm, veta, rho, color, delta_position_changed, delta_invested_changed, basis_position_changed, basis_invested_changed, vega_position_changed, vega_invested_changed, day_spread_result, delta_at_reset, basis_delta_at_reset, gamma_at_reset, theta_at_reset, vega_at_reset, base_price_at_reset, basis_at_reset, time_to_expiry_at_reset, volatility_at_reset) SELECT instrumentid, portfolioid, exchangeid, longposition, skewcashdelta, skewcashgamma, vega, theta, slope, updatetime, shortposition, marketpositionpnl, markettradingpnl, theoreticalpositionpnl, theoreticaltradingpnl,theoreticalvolatility, theoreticalprice, theoreticalbaseprice, averagebuyprice, averagesellprice, intradaylongposition, intradayshortposition, resettime, marketprice, theoreticalbeforeresetpositionpnl, theoreticalafterresettradingpnl, vanna, vomma, charm, veta, rho, color, delta_position_changed, delta_invested_changed, basis_position_changed, basis_invested_changed, vega_position_changed, vega_invested_changed, day_spread_result, delta_at_reset, basis_delta_at_reset, gamma_at_reset, theta_at_reset, vega_at_reset, s0_at_reset, basis_at_reset, t_at_reset, volatility_at_reset FROM RISK_temp;

-- 删除备份表
drop table RISK_temp;