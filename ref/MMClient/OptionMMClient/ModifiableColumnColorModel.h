#pragma once

#include <QColor>

class ModifiableColumnColorModel
{
public:
	virtual void setBackgroundColorByColumn(int column_, QColor color_) = 0;
	virtual void setTextColorByColumn(int column_, QColor color_) = 0;
	virtual QColor getBackgroundColorByColumn(int column_) const = 0;
	virtual QColor getTextColorByColumn(int column_) const = 0;
};