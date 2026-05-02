#pragma once

#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QKeyEvent>
#include <QSizePolicy>
#include <QValidator>
#include <QMargins>

#include "DataTypes.h"
#include "FramelessDialog.h"

class NoFocusPushButton : public QPushButton
{
public:
	NoFocusPushButton(QWidget *parent = nullptr) :QPushButton(parent) { initialize(); };
	NoFocusPushButton(const QString &text, QWidget *parent = nullptr) :QPushButton(text, parent) { initialize(); };
	NoFocusPushButton(const QIcon& icon, const QString &text, QWidget *parent = nullptr) :QPushButton(icon, text, parent) { initialize(); };
	virtual ~NoFocusPushButton() = default;

private:
	void initialize()
	{
		setFocusPolicy(Qt::FocusPolicy::NoFocus);
		setFixedSize(20, 20);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	};
};

class LineDisplayEditor :public QLineEdit
{
	Q_OBJECT

public:
	LineDisplayEditor(QWidget *parent = nullptr) :QLineEdit(parent) { initialize(); };
	LineDisplayEditor(const QString &text, QWidget *parent = nullptr) : QLineEdit(text, parent) { initialize(); };
	virtual ~LineDisplayEditor() = default;

	void mouseDoubleClickEvent(QMouseEvent *) override;
	void focusOutEvent(QFocusEvent *) override;
	void keyPressEvent(QKeyEvent *) override;

signals:
	void setValue(QString newValue_);
	void recoverValue();

private:
	bool _editMode = false;
	void initialize()
	{
		setReadOnly(true);
		setFixedSize(40, 20);
		setTextMargins(QMargins(0, 0, 0, 0));
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		setAutoFillBackground(true);
		setAlignment(Qt::AlignRight);
		auto doubleValidator = new QDoubleValidator();
		setValidator(doubleValidator);
	};
};

class ExpiryParameterSetting : public FramelessDialog
{
	Q_OBJECT

public:
	static ExpiryParameterSetting& getInstance()
	{
		static ExpiryParameterSetting instance;
		return instance;
	}
	virtual ~ExpiryParameterSetting() = default;

public slots:
	void onExpiryDataChange(ExchangeId exchangeId_, QString underlyingId_, QDate expDate_, ExpiryDataFields field_);
	void reset();

private:
	ExpiryParameterSetting(QWidget *parent = Q_NULLPTR);
	ExpiryParameterSetting(ExpiryParameterSetting const& other_) = delete;
	ExpiryParameterSetting(ExpiryParameterSetting& other_) = delete;
	ExpiryParameterSetting& operator=(ExpiryParameterSetting const& rhs_) = delete;

	void initialize();

	class UnderlyingController : public QObject
	{
	public:
		UnderlyingController(QObject *parent = nullptr) : QObject(parent) {};
		virtual ~UnderlyingController() = default;

		bool isShow = true;

		LineDisplayEditor* baseOffsetStep = nullptr;
		LineDisplayEditor* volOffsetStep = nullptr;
		NoFocusPushButton* panicMultiplierResetButton = nullptr;
		LineDisplayEditor* spreadManualMultiplierStep = nullptr;
		NoFocusPushButton* spreadManualMultiplierMinus = nullptr;
		NoFocusPushButton* spreadManualMultiplierPlus = nullptr;

		double baseOffsetStepNum = 0.0;
		double volOffsetStepNum = 0.0;
		double spreadManualMultiplierStepNum = 0.0;

		void resetPanicModeMultiplier(bool flag = false);
		void recoverBaseOffsetStep();
		void recoverVolOffsetStep();
		void recoverSpreadManualMultiplierStep();
		void setBaseOffsetStep(QString newValue_);
		void setVolOffsetStep(QString newValue_);
		void setSpreadManualMultiplierStep(QString newValue_);
		void plusSpreadManualMultiplier(bool flag = false);
		void minusSpreadManualMultiplier(bool flag = false);

		ExchangeId exchangeId;
		QString underlyingId;
	};

	class ExpiryController : public QObject
	{
	public:
		ExpiryController(QObject *parent = nullptr) : QObject(parent) {};
		virtual ~ExpiryController() = default;

		std::shared_ptr<ExpiryData> pExpiry = nullptr;
		UnderlyingController* pUnderlyingController = nullptr;

		bool isShow = true;
		
		NoFocusPushButton* baseOffsetMinus = nullptr;
		LineDisplayEditor* baseOffsetEdit = nullptr;
		NoFocusPushButton* baseOffsetPlus = nullptr;

		QLabel* impliedBaseOffsetLabel = nullptr;

		NoFocusPushButton* volOffsetMinus = nullptr;
		LineDisplayEditor* volOffsetEdit = nullptr;
		NoFocusPushButton* volOffsetPlus = nullptr;

		LineDisplayEditor* panicModeMultiplierLabel = nullptr;
		NoFocusPushButton* resetPanicMultiplierButton = nullptr;

		NoFocusPushButton* spreadManualMultiplierMinus = nullptr;
		LineDisplayEditor* spreadManualMultiplierEdit = nullptr;
		NoFocusPushButton* spreadManualMultiplierPlus = nullptr;

		void recoverBaseOffset();
		void setBaseOffset(QString newValue_);
		void plusBaseOffset(bool flag = false);
		void minusBaseOffset(bool flag = false);

		void recoverVolOffset();
		void setVolOffset(QString newValue_);
		void plusVolOffset(bool flag = false);
		void minusVolOffset(bool flag = false);

		void resetPanicModeMultiplier(bool flag = false);

		void recoverSpreadManualMultiplier();
		void setSpreadManualMultiplier(QString newValue_);
		void plusSpreadManualMultiplier(bool flag = false);
		void minusSpreadManualMultiplier(bool flag = false);
	};
	
	QMap<ExchangeId, QMap<QString, UnderlyingController*>> _underlyingDataTreeMap;
	QMap<ExchangeId, QMap<QString, QMap<QDate, ExpiryController*>>> _expiryDataTreeMap;

	QTreeWidget* _tree;
	//QLabel* _noDataLabel;
	QMap<ExchangeId, QTreeWidgetItem*> _exchangeWidgets;
	QMap<ExchangeId, QMap<QString, QTreeWidgetItem*>> _underlyingWidgets;
	QMap<ExchangeId, QMap<QString, QMap<QDate, QTreeWidgetItem*>>> _expiryWidgets;

	QVBoxLayout* _mainLayout;

	//double _defaultBaseOffsetStep = 0.5;
	double _defaultVolOffsetStep = 0.01;
	double _defaultSpreadManualMultiplierStep = 0.1;

public:
	const QMap<ExchangeId, QMap<QString, QMap<QDate, ExpiryController*>>>& getExpiryMap() { return _expiryDataTreeMap; };
};