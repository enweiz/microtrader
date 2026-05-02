#include "StrategyTableDelegate.h"
#include "EditStrategyParameterDialog.h"
#include "ApplyStrategyDialog.h"
#include "PortfolioDataModel.h"
#include "StrategyActiveActionDialog.h"

#include <memory>
#include <QComboBox>
#include <QtGlobal>

using namespace std;

QWidget* StrategyTableDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	auto column = static_cast<StrategyColumnHeader>(index.column());
	if (column == StrategyColumnHeader::PARAMETERS)
	{
		auto pStrategy = index.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>();
		if (!pStrategy->editWindow)
		{
			if (pStrategy->strategyTypeId == StrategyTypeId::ENHANCED_FUTURE_HEDGE_DETECT_ACTIVE_QUOTING_ADJUST_STRATEGY)
			{
				pStrategy->editWindow = new StrategyActiveActionDialog(pStrategy, parent);
			}
			else
			{
				pStrategy->editWindow = new EditStrategyParameterDialog(pStrategy, parent);
			}

			pStrategy->editWindow->setWindowTitle("StrategyParameterEditor-" + QString::number(pStrategy->index) + "-" + pStrategy->comments);
		}
		// 解决多客户端参数更新问题 [9/23/2020 liujl5]
		auto parameters = pStrategy->parameters.split(INNER_LEVEL_1_DELIMINATOR);
		auto parameterNames = pStrategy->parameterNameList.split(INNER_LEVEL_1_DELIMINATOR, QString::SkipEmptyParts);
		pStrategy->editWindow->setData(parameters, pStrategy->strategyTypeId, parameterNames, true); 
		pStrategy->editWindow->show();
		return nullptr;
	}
	else if (column == StrategyColumnHeader::APPLIED_INSTRUMENTS)
	{
		auto pStrategy = index.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>();
		auto editor = new ApplyStrategyDialog(pStrategy, parent);
		return editor;
	}
	else if (column == StrategyColumnHeader::PRICE_SUGGESTOR)
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto key : PriceSuggestorText.keys())
		{
			if (key > PriceSuggestor::UNKNOWN)
			{
				editor->addItem(PriceSuggestorText.value(key, ""));
			}
		}
		return editor;
	}
	else if (column == StrategyColumnHeader::PORTFOLIO_ID)
	{
		auto editor = new QComboBox(parent);
		editor->setEditable(false);
		for (auto portfolio : PortfolioDataModel::getInstance().data())
		{
			editor->addItem(portfolio.portfolioName);
		}
		return editor;
	}
	else
	{
		return QStyledItemDelegate::createEditor(parent, option, index);
	}
}

void StrategyTableDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
	auto column = static_cast<StrategyColumnHeader>(index.column());
	if (column == StrategyColumnHeader::PARAMETERS)
	{
		//auto pStrategy = index.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>();
		//auto parameters = pStrategy->parameters.split(INNER_LEVEL_1_DELIMINATOR);
		//auto parameterNames = pStrategy->parameterNameList.split(INNER_LEVEL_1_DELIMINATOR, QString::SkipEmptyParts);
		//auto editorDialog = qobject_cast<EditStrategyParameterDialog*>(editor);
		//editorDialog->setData(parameterNames, parameters, pStrategy->strategyTypeId);
	}
	else if (column == StrategyColumnHeader::APPLIED_INSTRUMENTS)
	{
		auto pStrategy = index.data(Qt::UserRole).value<std::shared_ptr<StrategyData>>();
		auto appliedInstruments = pStrategy->appliedInstruments.split(INNER_LEVEL_2_DELIMINATOR); 
		auto editorDialog = qobject_cast<ApplyStrategyDialog*>(editor);
		editorDialog->setData(appliedInstruments);
	}
	else if (column == StrategyColumnHeader::PRICE_SUGGESTOR)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		auto ind = comboBox->findText(index.data(Qt::EditRole).toString());
		if (ind >= 0)
			comboBox->setCurrentIndex(ind);
	}
	else if (column == StrategyColumnHeader::PORTFOLIO_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		auto ind = comboBox->findText(index.data(Qt::EditRole).toString());
		if (ind >= 0)
			comboBox->setCurrentIndex(ind);
	}
	else
	{
		QStyledItemDelegate::setEditorData(editor, index);
	}
}

void StrategyTableDelegate::setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const
{
	auto column = static_cast<StrategyColumnHeader>(index.column());
	if (column == StrategyColumnHeader::PARAMETERS)
	{
		//auto editorDialog = qobject_cast<EditStrategyParameterDialog*>(editor);
		//model->setData(index, editorDialog->getData());
	}
	else if (column == StrategyColumnHeader::PRICE_SUGGESTOR)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		model->setData(index, static_cast<int>(PriceSuggestorText.key(comboBox->currentText())));
	}
	else if (column == StrategyColumnHeader::PORTFOLIO_ID)
	{
		auto comboBox = qobject_cast<QComboBox*>(editor);
		model->setData(index, PortfolioDataModel::getInstance().getPortfolioIdByName(comboBox->currentText()));
	}
	else
	{
		QStyledItemDelegate::setModelData(editor, model, index);
	}
}

void StrategyTableDelegate::updateEditorGeometry(QWidget *editor,
	const QStyleOptionViewItem &option,
	const QModelIndex &index) const {
	// 修改弹出窗口位置错误，跑偏到最上方看不到标题栏 [4/23/2020 liujl5]
	if (Q_NULLPTR == qobject_cast<QDialog*>(editor))
	{
		QStyledItemDelegate::updateEditorGeometry(editor, option, index);
	}
}

//void  StrategyTableDelegate::commitEditorDialog()
//{
//	auto editorDialog = qobject_cast<QWidget*>(sender());
//	emit commitData(editorDialog);
//}