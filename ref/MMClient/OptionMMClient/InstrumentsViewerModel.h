#pragma once

#include <QAbstractItemModel>

class InstrumentsViewerModel : public QAbstractItemModel
{
	Q_OBJECT

public:
	InstrumentsViewerModel(QObject *parent);
	~InstrumentsViewerModel();
};
