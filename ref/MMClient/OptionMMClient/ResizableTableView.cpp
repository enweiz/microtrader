#include "ResizableTableView.h"
#include <QHeaderView>
#include <QApplication>
#include <QClipboard>

ResizableTableView::ResizableTableView(QWidget *parent)
	: QTableView(parent)
{
	verticalHeader()->setDefaultSectionSize(19);
}

void ResizableTableView::keyPressEvent(QKeyEvent* event)
{
	if (event->matches(QKeySequence::Copy))
	{
		auto& seleted = selectedIndexes();
		if (!seleted.isEmpty())
		{
			QString text;
			QMap<int, QList<QModelIndex>> dataMap;
			for (auto& index : seleted)
			{
				dataMap[index.row()] << index;
			}
			for (auto& rowList : dataMap)
			{
				QStringList rowContents;
				for (auto& index : rowList)
				{
					rowContents << index.data().toString();
				}
				text += rowContents.join("\t");
				text += "\n";
			}
			QApplication::clipboard()->setText(text);
		}
	}
	else if (event->matches(QKeySequence::Paste))
	{
		auto& seleted = selectedIndexes();
		if (!seleted.isEmpty())
		{
			QMap<int, QList<QModelIndex>> dataMap;
			for (auto& index : seleted)
			{
				dataMap[index.row()] << index;
			}

			QString text = QApplication::clipboard()->text();
			QStringList rowContents = text.split("\n", QString::SkipEmptyParts);
			auto rowSize = qMin(dataMap.size(), rowContents.size());
			for (int i = 0; i < rowSize; ++i)
			{
				auto& rowData = dataMap[dataMap.keys()[i]];
				QStringList columnContents = rowContents[i].split("\t");
				auto columnSize = qMin(rowData.size(), columnContents.size());
				for (auto j = 0 ; j < columnSize; ++j)
				{
					model()->setData(rowData[j], columnContents[j]);
				}
				text += rowContents.join("\t");
				text += "\n";
			}
		}
	}
	else
	{
		QTableView::keyPressEvent(event);
	}
}