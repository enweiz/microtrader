#include "AddCurveDialog.h"
#include "InstrumentDataModel.h"
#include "MessageService.h"
#include "VolatilityManagerModel.h"
#include <QDoubleValidator>
#include <QTextStream>

AddCurveDialog::AddCurveDialog(QString exchange_, QString underlying_, QString expiryDate_, QWidget *parent)
	: _exchange(exchange_), _underlying(underlying_), _expiryDate(expiryDate_), QDialog(parent)
{
	setupUi(this);
	setWindowTitle("Add Curve");
	createExchangeComboBox();
	createUnderlyingComboBox();
	createExpiryDateComboBox();
	createCurveTypeComboBox();

	createLineEdits();

	createBottonBox();

	auto currentExchangeText = _exchangeComboBox->itemText(0);
	_exchangeComboBox->setCurrentIndex(0);
	emit _exchangeComboBox->currentTextChanged(currentExchangeText);
	_underlyingComboBox->setCurrentIndex(0);
	auto currentUnderlyingText = _underlyingComboBox->itemText(0);
	emit _underlyingComboBox->currentTextChanged(currentUnderlyingText);

	createLayout();
}

AddCurveDialog::~AddCurveDialog()
{

}

void AddCurveDialog::createExchangeComboBox()
{
	//auto exchanges = InstrumentService::getInstance().getExchanges();
	_exchangeComboBox = new QComboBox(this);
	//_exchangeComboBox->addItems(exchanges);
	_exchangeComboBox->addItem(_exchange);
	_exchangeComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_exchangeComboBox->setEditable(false);
	_exchangeComboBox->setEnabled(false);
	//connect(_exchangeComboBox, &QComboBox::currentTextChanged, this, &AddCurveDialog::onExchangeChange);
}
void AddCurveDialog::createUnderlyingComboBox()
{
	/*QStringList underlyings;
	if (_exchangeComboBox != Q_NULLPTR)
		underlyings = InstrumentService::getInstance().getUnderlyingsForExchange(_exchangeComboBox->currentText());*/
	_underlyingComboBox = new QComboBox(this);
	//_underlyingComboBox->addItems(underlyings);
	_underlyingComboBox->addItem(_underlying);
	_underlyingComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_underlyingComboBox->setEditable(false);
	_underlyingComboBox->setEnabled(false);
	//connect(_underlyingComboBox, &QComboBox::currentTextChanged, this, &AddCurveDialog::onUnderlyingChange);
}
void AddCurveDialog::createExpiryDateComboBox()
{
	//QVector<QDate> expiryDates;
	//if (_exchangeComboBox != Q_NULLPTR && _underlyingComboBox != Q_NULLPTR)
	//	expiryDates = InstrumentService::getInstance().getExpiryDateForUnderlying(_exchangeComboBox->currentText(), _underlyingComboBox->currentText());
	//QStringList expiryStrings;
	//for (auto date : expiryDates)
	//{
	//	expiryStrings.push_back(date.toString("yyyy-MM-dd"));
	//}
	_expiryDateComboBox = new QComboBox(this);
	//_expiryDateComboBox->addItems(expiryStrings);
	_expiryDateComboBox->addItem(_expiryDate);
	_expiryDateComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_expiryDateComboBox->setEditable(false);
	_expiryDateComboBox->setEnabled(false);
}

void AddCurveDialog::createCurveTypeComboBox()
{
	_curveTypeComboBox = new QComboBox(this);
	_curveTypeComboBox->addItems(CurveTypeIdText.values());
	_curveTypeComboBox->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	_curveTypeComboBox->setEditable(false);
}

void AddCurveDialog::createLineEdits()
{
	auto validator = new QDoubleValidator();
	_nameLineEdit = new QLineEdit(this);
	_minSpotLineEdit = new QLineEdit(this);
	_maxSpotLineEdit = new QLineEdit(this);
	_minSigmaLineEdit = new QLineEdit(this);
	_maxSigmaLineEdit = new QLineEdit(this);

	_minSpotLineEdit->setValidator(validator);
	_maxSpotLineEdit->setValidator(validator);
	_minSigmaLineEdit->setValidator(validator);
	_maxSigmaLineEdit->setValidator(validator);
	
	_minSpotLineEdit->setText("1.00");
	_maxSpotLineEdit->setText("4.00");
	_minSigmaLineEdit->setText("0.00");
	_maxSigmaLineEdit->setText("1.00");
}

void  AddCurveDialog::createBottonBox()
{
	_buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
	connect(_buttonBox, &QDialogButtonBox::accepted, this, &AddCurveDialog::accept);
	connect(_buttonBox, &QDialogButtonBox::rejected, this, &AddCurveDialog::reject);
	connect(this, &AddCurveDialog::accepted, this, &AddCurveDialog::onDialogAccept);
}

void AddCurveDialog::createLayout()
{
	_layout = new QFormLayout();
	_layout->addRow("Name:", _nameLineEdit);
	_layout->addRow("Exchange:", _exchangeComboBox);
	_layout->addRow("Underlying:", _underlyingComboBox);
	_layout->addRow("Expiry Date:", _expiryDateComboBox);
	_layout->addRow("Curve Name:", _curveTypeComboBox);
	_layout->addRow("Min Spot:", _minSpotLineEdit);
	_layout->addRow("Max Spot:", _maxSpotLineEdit);
	_layout->addRow("Min Sigma:", _minSigmaLineEdit);
	_layout->addRow("Max Sigma:", _maxSigmaLineEdit);
	_layout->addRow(_buttonBox);

	setLayout(_layout);
}

void AddCurveDialog::onExchangeChange(const QString &exchange_)
{
	ExchangeId exchangeId = ExchangeIdText.key(exchange_);
	auto underlyings = InstrumentDataModel::getInstance().getUnderlyingsForExchange(exchangeId);
	_underlyingComboBox->clear();
	_underlyingComboBox->addItems(underlyings);
}

void AddCurveDialog::onUnderlyingChange(const QString &underlying_)
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchangeComboBox->currentText());
	auto expiryDates = InstrumentDataModel::getInstance().getExpiryDateForUnderlying(exchangeId, underlying_);
	QStringList expiryDateStrings;
	for (auto date : expiryDates)
	{
		expiryDateStrings.push_back(date.toString("yyyy-MM-dd"));
	}
	_expiryDateComboBox->clear();
	_expiryDateComboBox->addItems(expiryDateStrings);
}

void AddCurveDialog::onDialogAccept()
{
	ExchangeId exchangeId = ExchangeIdText.key(_exchange);
	VolatilityManagerModel::getInstance().addCurve(exchangeId, _underlying, QDate::fromString(_expiryDate, "yyyy-MM-dd"), _nameLineEdit->text(), CurveTypeIdText.key(_curveTypeComboBox->currentText()), _minSigmaLineEdit->text().toDouble(), _maxSigmaLineEdit->text().toDouble(), _minSpotLineEdit->text().toDouble(), _maxSpotLineEdit->text().toDouble());
}