#include "IDataCenter.h"
#include "strategy/StrategyFactory.h"

extern event_handle g_hEvent;
// 数据处理及交易主线程
IDataCenter * G_pDataCenter = NULL;

void IDataCenter::Execute()
{
	//timeBeginPeriod(1);
	if (!g_isBackTest && InitSystem())
	{
		event_set(g_hEvent);

		//交易初始化完成后再初始化策略
		while (m_Status == RUNNING && !m_BoReadyTrade)Sleep(1000);
		InitStrategys();

		while (m_Status == RUNNING)
		{
			int Ref = MilliSecondOfDay();

			if ( Ref > g_OrderRef )
				g_OrderRef = Ref;

			// 处理交易消息
			bool havetrademsg = ProcTradeMsg();
			// 更新行情数据
			bool havemarketmsg = UpdateMarketData();
			// 运行指标
			if (havemarketmsg)
				RunIndicators();
			// 运行策略库
			if(havetrademsg || havemarketmsg)RunStrategys();

			Sleep(1);
		}
	}
}

IDataCenter::IDataCenter(CMarketDataStore * pDataStore)
{
	m_pDataStore = pDataStore;
	

	m_FirstNode = NULL;    // 消息队列首节点
	m_LastNode = NULL;     // 消息队列末节点
	

	m_FirstTradeMsgNode = NULL;    // 消息队列首节点
	m_LastTradeMsgNode = NULL;     // 消息队列末节点

	m_BoReadyTrade = false;
	m_BoNewDay = false;
}

IDataCenter::~IDataCenter()
{

}

void IDataCenter::AddTickData( CThostFtdcDepthMarketDataField *pDepthMarketData, bool bodepth )
{
	TickDataNode * pNode = new TickDataNode;

	pNode->Next = NULL;
	pNode->bodepth = bodepth;
	pNode->pDepthMarketData = new CThostFtdcDepthMarketDataField;
	memcpy(pNode->pDepthMarketData,pDepthMarketData,sizeof(CThostFtdcDepthMarketDataField));

	lock_guard<mutex>locker(m_TickDataMutex);
	if (m_LastNode)
		m_LastNode->Next = pNode;
	else
		m_FirstNode = pNode;

	m_LastNode = pNode;
}

void IDataCenter::AddTradeMsg( TRADE_MSG Ident, void * pData, int iLen, int nParam)
{
	if (pData == NULL || iLen <= 0) return;

	TradeMsgNode * pNode = new TradeMsgNode;

	pNode->MsgIdent = Ident;
	pNode->pBuff = new byte[iLen];
	memcpy(pNode->pBuff, pData, iLen);
	pNode->Bufflen = iLen;
	pNode->Param = nParam;
	pNode->Next = NULL;

	lock_guard<mutex>locker(m_TradeMsgMutex);
	if (m_LastTradeMsgNode)
		m_LastTradeMsgNode->Next = pNode;
	else
		m_FirstTradeMsgNode = pNode;

	m_LastTradeMsgNode = pNode;
}

void IDataCenter::AddInstrumentMsg(CThostFtdcInstrumentField * pInstrument)
{

	if (InstrumentMsgMap.find(pInstrument->InstrumentID) == InstrumentMsgMap.end())
	{
		CThostFtdcInstrumentField *pInstr = new CThostFtdcInstrumentField();
		memcpy(pInstr, pInstrument, sizeof(CThostFtdcInstrumentField));
		InstrumentMsgMap.insert(pair<string, CThostFtdcInstrumentField *>(pInstrument->InstrumentID, pInstr));
	}


}
CThostFtdcInstrumentField* IDataCenter::GetInstrumentMsg(string symbol)
{
	return InstrumentMsgMap.find(symbol) != InstrumentMsgMap.end() ? InstrumentMsgMap[symbol] : NULL;
}

void IDataCenter::PrintInstrumentMsg()
{
	for (map<string, CThostFtdcInstrumentField *>::iterator iter = InstrumentMsgMap.begin(); iter != InstrumentMsgMap.end(); iter++) {
		//cout << iter->first << endl;
		cerr << "交易<--| 合约:" << iter->second->InstrumentID
			<< " 交割月:" << iter->second->DeliveryMonth
			<< " 多头保证金率:" << iter->second->LongMarginRatio
			<< " 空头保证金率:" << iter->second->ShortMarginRatio << endl;
	}
}

void IDataCenter::BackTest()
{
}

void IDataCenter::BackTestTickData()
{
	// 获取股指实例
	CInstrumentData * pInstrument = m_pDataStore->GetInstrument("IF1303");

	if (pInstrument)
		pInstrument->BackTestTickData();
}

bool IDataCenter::UpdateMarketData()
{
	if (NULL == m_pDataStore) return false; 

	TickDataNode * workNode = NULL;
	TickDataNode * nextNode = NULL;
	{
		lock_guard<mutex>locker(m_TickDataMutex);
		workNode = m_FirstNode;
		m_FirstNode = NULL;
		m_LastNode = NULL;
	}

	// 没有可更新的数据直接退出
	if (NULL == workNode) return false;	

	// 更新数据
	while (workNode)
	{
		nextNode = workNode->Next;

		CInstrumentData * pInstrument = m_pDataStore->GetInstrument(workNode->pDepthMarketData->InstrumentID);

		if (pInstrument)
		{
			if (workNode->bodepth)
				pInstrument->PushDepthData(workNode->pDepthMarketData);
			else
				pInstrument->PushData(workNode->pDepthMarketData);
		}
		delete workNode->pDepthMarketData;
		delete workNode;
		workNode = nextNode;
	}
	return true;
}

bool IDataCenter::ProcTradeMsg()
{
	TradeMsgNode * workNode = NULL;
	TradeMsgNode * nextNode = NULL;

	{
		lock_guard<mutex>locker(m_TradeMsgMutex);
		workNode = m_FirstTradeMsgNode;
		m_FirstTradeMsgNode = NULL;
		m_LastTradeMsgNode = NULL;
	}

	// 没有要处理的消息直接退出
	if (NULL == workNode) return false;	

	// 更新数据
	while (workNode)
	{
		nextNode = workNode->Next;

		switch(workNode->MsgIdent)
		{
		case TM_OnRspOrderInsert:
			if (workNode->Bufflen == sizeof(CThostFtdcInputOrderField))
				ProcOrderInsert((CThostFtdcInputOrderField*)workNode->pBuff, workNode->Param);
				delete (CThostFtdcInputOrderField*)workNode->pBuff;
			break;
		case TM_OnRtnOrder:
			if (workNode->Bufflen == sizeof(CThostFtdcOrderField))
				ProcRtnOrder((CThostFtdcOrderField *)workNode->pBuff);
				delete (CThostFtdcOrderField*)workNode->pBuff;
			break;
		case TM_OnRtnTrade:
			if (workNode->Bufflen == sizeof(CThostFtdcTradeField))
				ProcRtnTrade((CThostFtdcTradeField *)workNode->pBuff);
				delete (CThostFtdcTradeField*)workNode->pBuff;
			break;
		case TM_OnRspOrderAction:
			if (workNode->Bufflen == sizeof(CThostFtdcInputOrderActionField))
				ProcRspOrderAction((CThostFtdcInputOrderActionField *)workNode->pBuff, workNode->Param);
				delete (CThostFtdcInputOrderActionField*)workNode->pBuff;
			break;
		}

		delete workNode;
		workNode = nextNode;
	}
	return true;
}

void IDataCenter::RunStrategys()
{
	if (!g_isBackTest && !m_BoReadyTrade) return;

	int size = m_StrategyLibrary.size();

	IStrategy * Robot;
	for (int i = 0; i < size; i++)
	{
		Robot = m_StrategyLibrary[i];
		Robot->Run();
	}
}


void IDataCenter::RunIndicators()
{
	if (!g_isBackTest && !m_BoReadyTrade) return;

	int size = m_Indicators.size();

	IIndicator * ind = NULL;
	for (int i = 0; i < size; i++)
	{
		ind = m_Indicators[i];
		ind->Run();
	}
}

void IDataCenter::InitStrategys()
{
	CIniFile IniFlie;

	IniFlie.SetPath("Config/strategy.ini");

	if (!IniFlie.ReadFile())
	{
		cout << "----没有载入策略----" << endl;
		return;
	}

	int n = 1;
	char strNum[4] = { 0 };
	//_itoa_s(n, strNum, sizeof(strNum), 10);
	sprintf(strNum, "%d", n);
	string KeyID = "strategy";
	KeyID += strNum;

	cout << "/*-----------------------初始化CTP策略-----------------------------*/" << endl;
	int MaxAccountNo = m_Accounts.size();
	while (IniFlie.FindKey(KeyID) != CIniFile::noID)
	{

		int stype = IniFlie.GetValueI(KeyID, "stype", -1);

		string sname = IniFlie.GetValue(KeyID, "sname");

		int AccountNo = IniFlie.GetValueI(KeyID, "AccountNo", 1);


		if (g_isBackTest || (AccountNo > 0 && AccountNo <= MaxAccountNo))
		{
			IStrategy * pStrategy = CreateStrategy(stype);

			if (pStrategy)
			{

				if (pStrategy->Init(&IniFlie, KeyID))
				{

					pStrategy->SetAccount(AccountNo);

					if (!g_isBackTest)
					{
						CAccount* pAccount = m_Accounts[AccountNo - 1];
						cout << sname << "[" << pAccount->m_investorid << "]初始化成功" << endl;
					}
					else
						cout << sname << "[BackTest]初始化成功" << endl;

					m_StrategyLibrary.push_back(pStrategy);
				}
				else
				{
					cout << "[Error]" << sname << "初始化失败" << endl;
					delete pStrategy;
				}
			}
			else
				cout << "[Error]" << sname << "不存在" << endl;
		}
		else
			cout << "[Error]" << sname << "没有指定交易账户" << endl;

		n++;
		//_itoa_s(n, strNum, sizeof(strNum), 10);
		sprintf(strNum, "%d", n);
		KeyID = "strategy";
		KeyID += strNum;


	}
}


void IDataCenter::AddStrategyOrderMap(IStrategy* Strategy, int orderref)
{
	if (Strategy && orderref > 0)
		m_Order_StrategyMap[orderref] = Strategy;
}

void IDataCenter::LogMsg(CThostFtdcInputOrderField * pMsg)
{

}

void IDataCenter::LogMsg(CThostFtdcOrderField * pMsg)
{

}

void IDataCenter::LogMsg(CThostFtdcTradeField * pMsg)
{

}

void IDataCenter::LogMsg(CThostFtdcInputOrderActionField * pMsg)
{

}

void IDataCenter::LoadKLineFromFile(string insname, string filename, PERIOD_TYPE period)
{
	// 获取合约实例
	CInstrumentData * pInstrument = m_pDataStore->GetInstrument(insname);

	// 从文件中导入K线数据
	if (pInstrument)
		pInstrument->LoadKLineFromFile(filename, period);
}

void IDataCenter::LoadTickDataFromFile(string insname, string filename)
{
	// 获取合约实例
	CInstrumentData * pInstrument = m_pDataStore->GetInstrument(insname);

	// 从文件中导入K线数据
	if (pInstrument)
		pInstrument->LoadTickData(filename);
}

void IDataCenter::ProcOrderInsert(CThostFtdcInputOrderField * pMsg, int param)
{
	int orderref = atoi(pMsg->OrderRef);

	IStrategy * Strategy = m_Order_StrategyMap[orderref];

	if (Strategy)
	{
		if (param == 0)
			Strategy->OnOrderChg(orderref, os_submit_ok);
		else
			Strategy->OnOrderChg(orderref, os_submit_fail);
	}
}

void IDataCenter::ProcRtnOrder(CThostFtdcOrderField * pMsg)
{
	int orderref = atoi(pMsg->OrderRef);

	IStrategy * Strategy = m_Order_StrategyMap[orderref];

	if (Strategy)
		Strategy->OnOrderChg(orderref, pMsg);
	else
	{
#ifdef TEST
		char logmsg[300];
		snprintf(logmsg, sizeof(logmsg), ",外部报单,%d,%.3f,%d,%d,%c,%c,%s",
			pMsg->BrokerOrderSeq, pMsg->LimitPrice, pMsg->VolumeTotal, GetLocalStatus(pMsg->OrderStatus),
			pMsg->CombOffsetFlag[0], pMsg->Direction, pMsg->StatusMsg);
		_log(logmsg);
#endif
	}
}


void IDataCenter::ProcRtnTrade(CThostFtdcTradeField * pMsg)
{
	// 这里必须还是用OrderRef来确定哪个策略的成交单
	int orderref = atoi(pMsg->OrderRef);

	IStrategy * Strategy = m_Order_StrategyMap[orderref];

	if (Strategy)
		Strategy->OnOrderTraded(orderref, pMsg);
	else
	{
#ifdef TEST
		char logmsg[300];
		snprintf(logmsg, sizeof(logmsg), ",外部成交,%d,%.3f,%d,%d,%c,%c,%s",
			orderref, pMsg->Price, pMsg->Volume, os_alltraded,
			pMsg->OffsetFlag, pMsg->Direction, pMsg->InstrumentID);
		_log(logmsg);
#endif
	}
}


void IDataCenter::ProcRspOrderAction(CThostFtdcInputOrderActionField * pMsg, int param)
{
	int orderref = atoi(pMsg->OrderRef);

	IStrategy * Strategy = m_Order_StrategyMap[orderref];

	if (Strategy)
		Strategy->OnOrderChg(orderref, pMsg, param);
}


IStrategy * IDataCenter::CreateStrategy(int stype)
{
	return CStrategyFactory::CreateStrategy(stype);

}

bool IDataCenter::InitSystem()
{
	CIniFile IniFlie;

	IniFlie.SetPath("Config/system.ini");

	if (!IniFlie.ReadFile())
	{
		_log("[Error] system.ini configuration error, system initialization failure....", 0, true);
		return false;
	}
	else {
		//_log("[OK] system.ini 配置OK", 0, true);
	}

	string KeyID = "MarketData";

	if (IniFlie.FindKey(KeyID) != CIniFile::noID)
	{
		// 经纪商编号
		string BrokerID = IniFlie.GetValue(KeyID, "BrokerID");
		if (BrokerID == "")
		{
			_log("[Error]system.ini not configured BrokerID", 0, true);
			return false;
		}
		else {
			//_log("[OK] system.ini BrokerID配置OK", 0, true);
		}
		//strlcpy(path, src, sizeof(path));
		//strcpy_s(g_mdBrokerID, sizeof(g_mdBrokerID), BrokerID.c_str());
		strncpy(g_mdBrokerID, BrokerID.c_str(), sizeof(g_mdBrokerID));
		// 经纪商名称
		string BrokerName = IniFlie.GetValue(KeyID, "BrokerName");
		// 投资者账号
		string InvestorID = IniFlie.GetValue(KeyID, "InvestorID");
		if (InvestorID == "")
		{
			_log("[Error]system.ini not configured InvestorID", 0, true);
			return false;
		}
		strncpy(g_mdInvestorID, InvestorID.c_str(), sizeof(g_mdInvestorID));

		// 投资者密码
		string PassWord = IniFlie.GetValue(KeyID, "PassWord");
		if (PassWord == "")
		{
			_log("[Error]system.ini not configured PassWord", 0, true);
			return false;
		}
		strncpy(g_mdPassWord, PassWord.c_str(), sizeof(g_mdPassWord));
		// 需要订阅的品种
		string Instruments = IniFlie.GetValue(KeyID, "Instruments");
		strncpy(g_Instruments, Instruments.c_str(), sizeof(g_Instruments));

		string deptInstruments = IniFlie.GetValue(KeyID, "deptInstruments");
		strncpy(g_depthinstrument, deptInstruments.c_str(), sizeof(g_depthinstrument));

		// CTP行情地址
		string mdServer = IniFlie.GetValue(KeyID, "TCPServer");
		if (mdServer == "")
		{
			_log("[Error]system.ini not configured TCPServer", 0, true);
			return false;
		}
		mdServer = "tcp://" + mdServer;
		strncpy(g_tcpmdFront, mdServer.c_str(), sizeof(g_tcpmdFront));
		// UDP行情地址
		mdServer = IniFlie.GetValue(KeyID, "UDPServer");
		if (mdServer != "")
		{
			mdServer = "tcp://" + mdServer;
			strncpy(g_udpmdFront, mdServer.c_str(), sizeof(g_udpmdFront));
		}

	}
	else
	{
		_log("[Error] Failed to initialize marketdata configuration:MarketData configuration does not exist in system.ini", 0, true);
		return false;
	}

	if (LoadAccounts()) {
		_log("[OK] Load account information successfully!", 0, true);

	}
	else {
		_log("[Error] Load account information faild!:Acount.ini...", 0, true);
		return false;
	}

	KeyID = "OrderDelInfo";
	string nowdate = GetNowDate();
	if (IniFlie.FindKey(KeyID) != CIniFile::noID)
	{
		string updatedate = IniFlie.GetValue(KeyID, "TradingDate");

		if (nowdate == updatedate)
		{
			int valnum = IniFlie.GetNumValues(KeyID);

			for (int i = 0; i < valnum; i++)
			{
				string valname = IniFlie.GetValueName(KeyID, i);
				if (valname != "TradingDate")
				{
					int val = IniFlie.GetValueI(KeyID, valname);
					m_DelSymbolNum[valname] = val;
				}
			}
		}
		else
		{
			if (IniFlie.DeleteKey(KeyID))
			{
				IniFlie.AddKeyName(KeyID);
				IniFlie.SetValue(KeyID, "TradingDate", nowdate);
				IniFlie.WriteFile();
				m_BoNewDay = true;
			}
		}
	}
	else
	{
		IniFlie.AddKeyName(KeyID);
		IniFlie.SetValue(KeyID, "TradingDate", nowdate);
		IniFlie.WriteFile();
		m_BoNewDay = true;
	}

	return true;
}

void IDataCenter::AddIndicators(IIndicator * pInd)
{
	m_Indicators.push_back(pInd);
}

void IDataCenter::AddDelNum(string symbol)
{
	if (symbol == "") return;

	int oldnum = m_DelSymbolNum[symbol];

	if (oldnum < 0) oldnum = 0;

	oldnum++;
	m_DelSymbolNum[symbol] = oldnum;

	if (oldnum > 400)
		cout << "Please note that[" << symbol << "]has cancel orders:" << oldnum << "times" << endl;

	CIniFile IniFlie;
	IniFlie.SetPath("Config/system.ini");

	if (IniFlie.ReadFile())
	{
		IniFlie.SetValueI("OrderDelInfo", symbol, oldnum);
		IniFlie.WriteFile();
	}
	else
		_log("[Error] system.ini Configuration error, AddDelNum failed...", 0, true);
}

int IDataCenter::GetDelNum(string symbol)
{
	return m_DelSymbolNum[symbol];
}

void IDataCenter::SaveDelNum()
{
	CIniFile IniFlie;
	IniFlie.SetPath("Config/system.ini");

	if (IniFlie.ReadFile())
	{
		map<string, int >::iterator it;
		for (it = m_DelSymbolNum.begin(); it != m_DelSymbolNum.end(); ++it)
		{
			string valname = it->first;
			int val = it->second;
			IniFlie.SetValueI("OrderDelInfo", valname, val);
			IniFlie.WriteFile();
		}
	}
	else
		_log("[Error] system.ini Configuration error, AddDelNum failed...", 0, true);
}

bool IDataCenter::LoadAccounts()
{
	CIniFile IniFlie;

	IniFlie.SetPath("Config/Accounts.ini");

	if (!IniFlie.ReadFile())
	{
		_log("[Error] Accounts.ini configuration error, Account initialization failed...", 0, true);
		return false;
	}

	int n = 1;
	char strNum[4] = { 0 };
	//_itoa_s(n, strNum, sizeof(strNum), 10);
	sprintf(strNum, "%d", n);
	string KeyID = "Account";
	KeyID += strNum;

	while (IniFlie.FindKey(KeyID) != CIniFile::noID)
	{
		// 经纪商编号
		string BrokerID = IniFlie.GetValue(KeyID, "BrokerID");
		// 经纪商名称
		string BrokerName = IniFlie.GetValue(KeyID, "BrokerName");
		// 投资者账号
		string InvestorID = IniFlie.GetValue(KeyID, "InvestorID");
		// 投资者密码
		string PassWord = IniFlie.GetValue(KeyID, "PassWord");
		// 交易地址
		string tdServer = IniFlie.GetValue(KeyID, "Server");

		CAccount * pAccount = new CAccount(BrokerID, BrokerName, InvestorID, PassWord, tdServer);
		m_Accounts.push_back(pAccount);

		n++;
		//_itoa_s(n, strNum, sizeof(strNum), 10);
		sprintf(strNum, "%d", n);
		KeyID = "Account";
		KeyID += strNum;
	}
	return true;
}

CtpTraderSpi* IDataCenter::GetTraderByAccountNo(int AccountNo)
{
	int AccountSize = m_Accounts.size();
	if (AccountNo > 0 && AccountNo <= AccountSize)
	{
		CAccount * pAccount = m_Accounts[AccountNo - 1];
		if (pAccount)
			return pAccount->GetTraderSpi();
	}
	return NULL;
}

void IDataCenter::InitAccounts()
{
	//cout<<m_Accounts.size()<<endl;
	//Sleep(1000);
	cerr << "/*-----------------------Initi CTP Accounts-----------------------------*/" << endl;
	for (unsigned int i = 0; i < m_Accounts.size(); i++)
	{
		CAccount* pAccount = m_Accounts[i];
		pAccount->InitApi();
		//Sleep(1000);
		Sleep(1000);
	}
}

void IDataCenter::BackTest_Init()
{
	InitStrategys();
}

void IDataCenter::BackTest_Run()
{
	int TickSize = m_backtestTickData.size();
	int i;

	if (m_backtestInstrument == "" || TickSize == 0)
		return;

	// 获取合约实例
	CInstrumentData * pInstrument = m_pDataStore->GetInstrument(m_backtestInstrument);

	// 导入Tick数据
	if (pInstrument)
	{
		for (i = 0; i < TickSize; i++)
		{
			// 更新Tick数据
			pInstrument->BackTest_PushData(m_backtestTickData[i]);
			// 运行指标
			RunIndicators();
			// 运行策略
			RunStrategys();
		}
	}
}

void IDataCenter::BackTest_LoadTickData(string insname, string filename)
{
	m_backtestInstrument = insname;
	TickData * pData = NULL;

	for (unsigned int i = 0; i < m_backtestTickData.size(); i++)
	{
		pData = m_backtestTickData[i];
		delete pData;
	}
	m_backtestTickData.clear();

	char Aline[100];
	char strTime[10];
	float lastprice, bidprice, askprice;
	int lastvol, bidvol, askvol, loadnum = 0;

	filename = "TickData/" + filename;
	ifstream fin(filename.c_str());

	while (fin.getline(Aline, _countof(Aline)))
	{
#ifdef _MSC_VER
		sscanf(Aline, "%8s,%f,%f,%f,%d,%d,%d", strTime, _countof(strTime),
			&lastprice, &bidprice, &askprice, &lastvol, &bidvol, &askvol);
#else
		sscanf(Aline, "%8s,%f,%f,%f,%d,%d,%d", strTime, &lastprice, &bidprice, &askprice, &lastvol, &bidvol, &askvol);
#endif


		time_t nTime = StrTimeToTime("20130331", strTime);

		TickData * pData = new TickData;

		pData->AskPrice[0] = askprice;
		pData->BidPrice[0] = bidprice;
		pData->AskVolume[0] = askvol;
		pData->BidVolume[0] = bidvol;
		pData->LastPrice = lastprice;
		pData->Volume = lastvol;
		pData->TickTime = nTime;

		m_backtestTickData.push_back(pData);

		loadnum++;
		if (loadnum % 1000 == 0)
			cout << "\rLoaded Ticks:" << loadnum << "...";
	}
	cout << "\rLoaded Ticks:" << loadnum << "   " << endl;
	cout << "Total Ticks:" << m_backtestTickData.size() << endl;

	fin.close();
}

CInstrumentData * IDataCenter::GetInstrument(string InsName)
{

	CInstrumentData * pInstrument = m_pDataStore->GetInstrument(InsName);

	return pInstrument;
}

int CAccount::m_AccountNum = 0;

CAccount::CAccount(string brokerid, string brokername, string investorid, string password, string server)
{
	// 经纪商编号
	//strcpy_s(m_brokerid, sizeof(m_brokerid), brokerid.c_str());
	strncpy(m_brokerid, brokerid.c_str(), sizeof(m_brokerid));
	// 经纪商名称
	m_brokername = brokername;
	// 投资者账号
	//strcpy_s(m_investorid, sizeof(m_investorid), investorid.c_str());strncpy strncpy_s
	strncpy(m_investorid, investorid.c_str(), sizeof(m_investorid));
	// 投资者密码
	//strcpy_s(m_password, sizeof(m_password), password.c_str());
	strncpy(m_password, password.c_str(), sizeof(m_password));
	// 交易地址
	server = "tcp://" + server;
	//strcpy_s(m_front, sizeof(m_front), server.c_str());
	strncpy(m_front, server.c_str(), sizeof(m_front));

	m_AccountNum++;
	m_AccountID = m_AccountNum;
}

CAccount::~CAccount()
{
	if (m_ptraderapi)
	{
		m_ptraderapi->Release();
		//delete m_ptraderspi;
	}
}

void CAccount::InitApi()
{
	char tddir[50];
	snprintf(tddir, sizeof(tddir), "td/%s", m_investorid);
	//strncpy(tddir, server.c_str(), sizeof(tddir));
	m_ptraderapi = CThostFtdcTraderApi::CreateFtdcTraderApi(tddir);
	m_ptraderspi = new CtpTraderSpi(m_ptraderapi, G_pDataCenter, this);
	m_ptraderapi->RegisterSpi((CThostFtdcTraderSpi*)m_ptraderspi);	// 注册事件类
	m_ptraderapi->SubscribePublicTopic(THOST_TERT_RESTART);			// 注册公有流
	m_ptraderapi->SubscribePrivateTopic(THOST_TERT_RESUME);			// 注册私有流
	m_ptraderapi->RegisterFront(m_front);							// 注册交易前置地址
	m_ptraderapi->Init();                                           // 接口线程启动, 开始工作

}
