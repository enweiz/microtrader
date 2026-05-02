-- Create table
drop table if exists EXPIRIES;
create table EXPIRIES
(
	exchangeid               NUMERIC not null,
	underlyingid             TEXT not null,
	expirydate               NUMERIC not null,
	isdeleted                TEXT default 'Y' not null,
	mintick                  NUMERIC not null,
	baseoffset               NUMERIC,
	voloffset                NUMERIC,
	panicmodemultiplier		 NUMERIC,
    spreadmanualmultiplier	 NUMERIC,
	iscontinuous             NUMERIC default 0,
    PRIMARY KEY (expirydate, underlyingid, exchangeid)
);

-- Create table
drop table if exists INSTRUMENT;
create table INSTRUMENT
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
    maxresponsedelaysec	     NUMERIC,
    totalcancelcount		 NUMERIC,
    maxtotalcancelcount      NUMERIC,
    totalsendcancelcount  	 NUMERIC,
    selfordersentvolumetoday NUMERIC,
    statistictradingday      NUMERIC,
    obligationfullfilcount	 NUMERIC,
    obligationcheckcount	 NUMERIC,
    target_position          NUMERIC default 0,
	r						 TEXT,
    fair_s0                  DOUBLE  default 0,
    hedgevolatility          NUMERIC default 0,
    isexcludefromcurvefitting NUMERIC default 0 not null,
    refinstrumentid          TEXT,
    hit_flag                 NUMERIC default 0 not null,
    hit_lots                 NUMERIC default 0 not null,
    baseoffset               NUMERIC default 0,
    net_volume_traded        NUMERIC default 0,
    instrument_group         TEXT,
    is_join_flag             NUMERIC default 0 not null,
    is_omm                   NUMERIC default 0 not null,
    hold                     NUMERIC default 0 not null,
    order_spread_ratio       DOUBLE  default 1,
    far_thresh               DOUBLE  default 0,
    near_thresh              DOUBLE  default 0,
    order_min_lots           NUMERIC default 0,
    order_lots               NUMERIC default 0,
    make_volume_total_volume NUMERIC default 0,
    make_volume_long_position   NUMERIC default 0,
    make_volume_short_position  NUMERIC default 0,
    make_volume_trade_percent   DOUBLE  default 0,
    make_volume_spread_pnl      DOUBLE  default 0,
    make_volume_penalty_pnl     DOUBLE  default 0,
    PRIMARY KEY (instrumentid, exchangeid, platformid)
);

-- Create table
drop table if exists PORTFOLIO;
create table PORTFOLIO
(
    portfolioname TEXT not null,
    PRIMARY KEY (portfolioname)
);

-- Create table
drop table if exists RISK;
create table RISK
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
	vanna				   NUMERIC default 0 not null,
	vomma				   NUMERIC default 0 not null,
	charm				   NUMERIC default 0 not null,
	veta				   NUMERIC default 0 not null,
	rho					   NUMERIC default 0 not null,
	color				   NUMERIC default 0 not null,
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
    base_price_at_reset    NUMERIC,
    time_to_expiry_at_reset NUMERIC,
    long_position_changed   NUMERIC NOT NULL,
    short_position_changed  NUMERIC NOT NULL,
    long_invested           NUMERIC default 0 NOT NULL,
    short_invested          NUMERIC default 0 NOT NULL,
    long_invested_changed   NUMERIC default 0 NOT NULL,
    short_invested_changed  NUMERIC default 0 NOT NULL,
    market_value_at_reset   NUMERIC default 0 NOT NULL,
    theoretical_value_at_reset NUMERIC default 0 NOT NULL,
    rho_at_reset            NUMERIC default 0 NOT NULL,
    shadowdelta_at_reset    NUMERIC default 0 NOT NULL,
    PRIMARY KEY (instrumentid, portfolioid, exchangeid)
);

-- Create table
drop table if exists POSITIONPRERESET;
create table POSITIONPRERESET
(
    instrumentid           TEXT not null,
    portfolioid            TEXT not null,
    exchangeid             TEXT not null,
    longposition           NUMERIC not null,
    shortposition          NUMERIC not null,
    averagebuyprice        NUMERIC default 0 not null,
    averagesellprice       NUMERIC default 0 not null,
    updatetime             TEXT default '1900-01-01 00:00:00',
    theoreticalprice	   NUMERIC default 0 not null,
    PRIMARY KEY (instrumentid, portfolioid, exchangeid)
);

-- Create table
drop table if exists POSITIONPRORESET;
create table POSITIONPRORESET
(
    instrumentid           TEXT not null,
    portfolioid            TEXT not null,
    exchangeid             TEXT not null,
    longposition           NUMERIC not null,
    shortposition          NUMERIC not null,
    averagebuyprice        NUMERIC default 0 not null,
    averagesellprice       NUMERIC default 0 not null,
    updatetime             TEXT default '1900-01-01 00:00:00',
    theoreticalprice	   NUMERIC default 0 not null,
    PRIMARY KEY (instrumentid, portfolioid, exchangeid)
);

-- Create table
drop table if exists STRATEGY;
create table STRATEGY
(
    strategyid            TEXT not null,
    pricingsuggestionid   TEXT not null,
    portfolioid           TEXT not null,
    strategytypeid        NUMERIC not null,
    isalive               TEXT,
    comments              TEXT,
    parameters            TEXT,
    level_                NUMERIC,
    isquoting             TEXT,
    usequote              TEXT,
    isquotedeleterequired TEXT,
    begrouped             TEXT,
    groupid               NUMERIC,
    isaffinity            TEXT,
    PRIMARY KEY (strategyid)
);

-- Create table
drop table if exists TRADES;
create table TRADES
(
    tradeid      TEXT not null,
    instrumentid TEXT not null,
    bsflag       TEXT not null,
    volume       NUMERIC not null,
    price        NUMERIC not null,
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
    delta        NUMERIC default 0,
    vega         NUMERIC default 0,
    basisquote   NUMERIC default 0,
    basistrade   NUMERIC default 0,
    trade_day    TEXT not null,
    exchange_trade_id TEXT,
    base_price_quote NUMERIC default 0,
    base_price_trade NUMERIC default 0,
    volatility_quote NUMERIC default 0,
    volatility_trade NUMERIC default 0,
    theoretical_price_quote NUMERIC default 0,
    theoretical_price_trade NUMERIC default 0,
    PRIMARY KEY (tradeid)
);

-- Create table
drop table if exists VOLATILITYCURVE;
create table VOLATILITYCURVE
(
    curvename                   TEXT not null,
    curvetypeid                 NUMERIC not null,
    exchangeid                  NUMERIC,
    underlyingid                TEXT,
    expdate                     NUMERIC,
    futurereferenceprice        NUMERIC,
    minsigma                    NUMERIC,
    maxsigma                    NUMERIC,
    minspot                     NUMERIC,
    maxspot                     NUMERIC,
    isfuturereferencepricefixed TEXT default 'N' not null,
    isapplied                   TEXT default 'N' not null,
    shouldautofitcurve          TEXT default 'N' not null,
    shouldautofitoffset         TEXT default 'N' not null,
    parameters                  TEXT,
    parameters_old              TEXT,
    PRIMARY KEY (curvename)
);

-- Create table
drop table if exists YIELDCURVE;
create table YIELDCURVE
(
    id          NUMERIC not null,
    name        TEXT,
    pointnumber NUMERIC,
    isavailable TEXT default 'N' not null,
    yieldcurve  TEXT,
    PRIMARY KEY (id)
);

-- Create table
drop table if exists RISKCONTROLLERPARAMETERS;
create table RISKCONTROLLERPARAMETERS
(
	scope				        TEXT not null,
	relativepricelimit      	NUMERIC default 0 not null,
	absolutepricelimit	        NUMERIC default 0 not null,
	positionlimit		        NUMERIC default 0 not null,
	volumelimit			        NUMERIC default 0 not null,
    net_position_limit          NUMERIC default 0 not null,
	PRIMARY KEY (scope)
);

-- Create table
drop table if exists NOTIFICATIONS;
create table NOTIFICATIONS
(
	id				NUMERIC not null,
	server			TEXT,
	type			TEXT,
	message			TEXT,
	timestp			TEXT,
	PRIMARY KEY (id)
);

-- Create table
drop table if exists QUOTEREQUESTS;
create table QUOTEREQUESTS
(
	instrumentid           TEXT not null,
	quoterequestid		   TEXT not null,
	exchangetime		   TEXT not null,
	responsedflag          TEXT not null,
	internalquoterequestid TEXT not null,
	PRIMARY KEY (internalquoterequestid)
);
