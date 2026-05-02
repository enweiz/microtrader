#include "OptionMMClient.h"
#include <QtWidgets/QApplication>
#include <QTableView>
#include <QTextCodec>
#include <QMessageBox>
#include <QString>
#include <QDir>
#include <QtGlobal>

#include <map>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/daily_file_sink.h>
#include <filesystem>

#include "TradingPageViewModel.h"
#include "MessageService.h"
#include "RiskSourceModel.h"
#include "StrategyDataModel.h"
#include "InstrumentDataModel.h"
#include "InstrumentDataSourceModel.h"
#include "OrderDataModel.h"
#include "ExecDataModel.h"
#include "QuoteRequestDataModel.h"
#include "TradeDataModel.h"
#include "PortfolioDataModel.h"
#include "VolatilityManagerModel.h"
#include "ZeroCouponYieldCurveData.h"
#include "SoundService.h"
#include "TradingTimeManager.h"
#include "OptionPricingUtilities.h"
#include "LoginService.h"
#include "LimitDialog.h"
#include "NotificationDataModel.h"
#include "RiskControlClient.h"
#include "ObligationStaterModel.h"
#include "AutoTimingStop.h"
#include "AbnormalNoticeDataModel.h"
#include "LoadingDialog.h"
#include "VolatilityHisGroup.h"
#include "QuoteListModel.h"
namespace fs = std::filesystem;

FILE *fd;

void myMessageOutput(QtMsgType type, const QMessageLogContext &context, const QString &msg)
{
	QByteArray localMsg = msg.toLocal8Bit();
	const char *file = context.file ? context.file : "";
	const char *function = context.function ? context.function : "";
	switch (type) {
	case QtDebugMsg:
		fprintf(fd, "Debug: %s (%s:%u, %s)\n", localMsg.constData(), file, context.line, function);
		break;
	case QtInfoMsg:
		fprintf(fd, "Info: %s (%s:%u, %s)\n", localMsg.constData(), file, context.line, function);
		break;
	case QtWarningMsg:
		fprintf(fd, "Warning: %s (%s:%u, %s)\n", localMsg.constData(), file, context.line, function);
		break;
	case QtCriticalMsg:
		fprintf(fd, "Critical: %s (%s:%u, %s)\n", localMsg.constData(), file, context.line, function);
		break;
	case QtFatalMsg:
		fprintf(fd, "Fatal: %s (%s:%u, %s)\n", localMsg.constData(), file, context.line, function);
		break;
	}
}

int main(int argc, char *argv[])
{
	fd = fopen("debug.log", "a");
	qInstallMessageHandler(myMessageOutput);

	QApplication a(argc, argv);
	a.setOrganizationName("CSC");
	a.setApplicationName("OptionMMClient");
	QFont f;
	f.setFamily("微软雅黑");
	f.setPointSize(9);
	a.setFont(f);

	bool isSuccess = fs::create_directory("log");
	auto logger = spdlog::daily_logger_mt("client", "log/OptionMMClient.log");

	CONFIG_FILE_PATH = QDir::currentPath() + "/config.ini";

	qRegisterMetaType<std::map<QString, QString>>("std::map<QString, QString>");
	qRegisterMetaType<QVector<QString>>("Qvector<QString>");
	qRegisterMetaType<RiskDataNew>("RiskDataNew");
	qRegisterMetaType<RespondResult>("RespondResult");
	qRegisterMetaType<InstrumentData>("InstrumentData");
	qRegisterMetaType<InstrumentData*>("InstrumentData*");
	qRegisterMetaType<std::shared_ptr<InstrumentData>>("std::shared_ptr<InstrumentData>");
	qRegisterMetaType<OrderData>("OrderData");
	qRegisterMetaType<ExecData>("ExecData");
	qRegisterMetaType<TradeData>("TradeData"); 
	qRegisterMetaType<ExchangeId>("ExchangeId");
	qRegisterMetaType<cms::MapMessage*>("cms::MapMessage*");
	qRegisterMetaType<std::shared_ptr<cms::MapMessage>>("std::shared_ptr<cms::MapMessage>"); 
	qRegisterMetaType<std::shared_ptr<VolatilityCurve>>("std::shared_ptr<VolatilityCurve>");
	qRegisterMetaType<std::shared_ptr<StrategyData>>("std::shared_ptr<StrategyData>");
	qRegisterMetaType<std::shared_ptr<OrderData>>("std::shared_ptr<OrderData>");
	qRegisterMetaType<std::shared_ptr<ExecData>>("std::shared_ptr<ExecData>");
	qRegisterMetaType<std::shared_ptr<QuoteRequestData>>("std::shared_ptr<QuoteRequestData>");

	activemq::library::ActiveMQCPP::initializeLibrary();
	auto messageService = &MessageService::getInstance();
	messageService->start();

	// 加载本地历史数据比较慢，与其他模块几乎无直接关联，放到多线程加载 [7/29/2020 liujl5]
	//VolatilityHisDataCenter::getInstance().loadHisDatas();
	if (!LoginService::getInstance().getMeLogIn())
	{
		// 停止加载本地历史数据 [7/29/2020 liujl5]
		//VolatilityHisDataCenter::getInstance().stopLoading();
		return 0;
	}

	UserType clientType = LoginService::getInstance().getUserType();
	if (clientType == UserType::Illegal)
	{
		QMessageBox::warning(0, "Illegal User Type", "User type is illegal. Exiting...");
		return 0;
	}
	else if (clientType == UserType::Monitor)
	{
		auto loadingDialog = new LoadingDialog();
		loadingDialog->show();

		loadingDialog->setHintProgress("初始化风控模型...", 0);
		if (!NotificationDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("初始化合约...", 25);
		if (!InstrumentDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("初始化投资组合...", 50);
		if (!PortfolioDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("初始化风险...", 75);
		if (!RiskSourceModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("初始化设置对话框...", 98);
		LimitDialog::getInstance().initialize();
		loadingDialog->setHintProgress("载入完成", 100);
		loadingDialog->close();

		RiskControlClient w;
		w.show();
		return a.exec();
	}
	else
	{
		auto loadingDialog = new LoadingDialog();
		loadingDialog->show();

		loadingDialog->setHintProgress("Initializing holidays...", 0);
		OptionPricingUtilities::initHolidays();
		loadingDialog->setHintProgress("Initializing exchange and underlyings...", 2);
		if (!InstrumentDataSourceModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Instrument...", 5);
		if (!InstrumentDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Portfolio...", 15);
		if (!PortfolioDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Risks...", 20);
		if (!RiskSourceModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing strategies...", 30);
		if (!StrategyDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Order...", 35);
		if (!OrderDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Quote Request...", 50);
		if (!QuoteRequestDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Trades...", 55);
		if (!TradeDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Volatility Curves...", 65);
		if (!VolatilityManagerModel::getInstance().initializeData())
		{
			return 0;
		} 

		loadingDialog->setHintProgress("Initializing Yieldcurve...", 70);
		if (!ZeroCouponYieldCurveDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Exchange Times...", 74);
		if (!TradingTimeManager::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Sound Service...", 76);
		if (!SoundService::getInstance().start())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Obligation Stater Model...", 80);
		if (!ObligationStaterModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Auto Timing Service...", 85);
		if (!AutoTimingService::getInstance().start())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing Abnormal Notice Data Model...", 88);
		if(!AbnormalNoticeDataModel::getInstance().initializeData())
		{
			return 0;
		}
		loadingDialog->setHintProgress("Initializing QuoteListModel Datas...", 90);		
		if (!QuoteListModel::getInstance().initializeData())
		{
			return 0;
		}

		loadingDialog->setHintProgress("Initializing History Datas...", 92); 
		VolatilityHisDataCenter::getInstance().loadHisDatas();
		VolatilityHisDataCenter::getInstance().waitForLoadHisDatas();

		loadingDialog->setHintProgress("Loading Finished.", 100);
		loadingDialog->close();


		OptionMMClient::getInstance().show();
		a.setQuitOnLastWindowClosed(true);
		return a.exec();
	}
}
