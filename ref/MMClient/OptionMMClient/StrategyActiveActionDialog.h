#pragma once

#include <QDialog>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QCheckBox>
#include <QTabWidget>
#include <QSet>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>

#include "EditStrategyParameterDialog.h"
#include "StrategyDataModel.h"

class EditModeCheckBox : public QCheckBox
{
	Q_OBJECT

public:
	EditModeCheckBox(EditStrategyParameterDialogBase *parent = nullptr) : QCheckBox(parent), _parent(parent) { init(); }
	EditModeCheckBox(const QString& text, EditStrategyParameterDialogBase *parent = nullptr) : QCheckBox(text, parent), _parent(parent) { init(); }

	void setCond(const bool cond)
	{
		_editMode = false;

		setStyleSheet("QCheckBox{color:black}");

		_oldCond = cond;
		setChecked(cond);
	}

private:
	bool _editMode = false;
	bool _oldCond;
	EditStrategyParameterDialogBase *_parent;
	
	void init()
	{
		_oldCond = isChecked();

		connect(this, &EditModeCheckBox::clicked,
			[this]()
		{
			if (isChecked() != _oldCond)
			{
				setStyleSheet("QCheckBox{color:red}");

				_editMode = true;
				_parent->setEditMode(true);
			}
		});
	}
};

class EditModeLineEdit : public QLineEdit
{
	Q_OBJECT

public:
	EditModeLineEdit(EditStrategyParameterDialogBase *parent = nullptr) : QLineEdit(parent), _parent(parent){ init(); }
	EditModeLineEdit(const QString& text, EditStrategyParameterDialogBase *parent = nullptr) : QLineEdit(text, parent), _parent(parent) { init(); }

	void setData(const QString& text)
	{
		_editMode = false;

		QBrush myBrush;
		QPalette palette;
		myBrush = QBrush(Qt::black, Qt::DiagCrossPattern);
		palette.setBrush(QPalette::Text, myBrush);
		setPalette(palette);

		_oldText = text;
		setText(text);
	}

private:
	bool _editMode = false;
	QString _oldText;
	EditStrategyParameterDialogBase *_parent;

	void init()
	{
		_oldText = text();

		connect(this, &EditModeLineEdit::editingFinished,
			[this]()
		{
			if (text() != _oldText)
			{
				QBrush myBrush;
				QPalette palette;
				myBrush = QBrush(Qt::red, Qt::DiagCrossPattern);
				palette.setBrush(QPalette::Text, myBrush);
				setPalette(palette);

				_editMode = true;
				_parent->setEditMode(true);
			}
		});
	}
};

enum class StrategyParameterEditorType
{
	LineEdit,
	CheckBox,
	Label,

	Undefined,
};

struct StrategyParameterItem
{
	StrategyParameterEditorType type = StrategyParameterEditorType::Undefined;
	QWidget* parameterEditor = Q_NULLPTR;
	bool isQuickParameter = false;
	bool isShowOnlyParameter = false;
	bool disableWhenActiving = false;
};

class NoFocusPushButton : public QPushButton
{
public:
	NoFocusPushButton(QWidget *parent = nullptr) : QPushButton(parent) { initialize(); };
	NoFocusPushButton(const QString &text, QWidget *parent = nullptr) : QPushButton(text, parent) { initialize(); };
	NoFocusPushButton(const QIcon& icon, const QString &text, QWidget *parent = nullptr) : QPushButton(icon, text, parent) { initialize(); };
	virtual ~NoFocusPushButton() = default;

private:
	void initialize()
	{
		setFocusPolicy(Qt::FocusPolicy::NoFocus);
		setFixedSize(20, 20);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	};
};

class StrategyActiveActionDialog : public EditStrategyParameterDialogBase
{
	Q_OBJECT

public:
	StrategyActiveActionDialog(std::shared_ptr<StrategyData> pStrategy_, QWidget *parent = Q_NULLPTR);

	void setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_);
	void setData(QStringList params_, StrategyTypeId type_, QStringList paramNames_, bool enforceRefresh_);
	QString getData() const;

	void setEditMode(bool flag);

private:
	QMap<int, StrategyParameterItem> _parameterItemMap;

	QStringList oldParameters;
	void setData(QStringList params_, bool enforceFlag = false, bool resetFlag = false);
	QString getData(bool isActive) const;

	bool initFlag = false;
	bool isActiving = false;
	bool _waitForSaveFlag = false;

	int _activeFlagParameterIndex;

	QVBoxLayout* _verticalLayout = Q_NULLPTR;
	QTabWidget* _paraTabs = Q_NULLPTR;

	QLabel *statusText;

	QLineEdit* adjustEndLineEdit;
	NoFocusPushButton *minusEndPushButton;
	NoFocusPushButton *plusEndPushButton;

	QLineEdit *timePeriodLineEdit;
	QLabel *leftTimeLabel;

	QPushButton *startPushButton;
	QPushButton *stopPushButton;

	QPushButton *savePushButton;
	QPushButton *revertPushButton;
};