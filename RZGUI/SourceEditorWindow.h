//
//  Copyright (c) 2024 Gonzalo José Carracedo Carballal
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License as
//  published by the Free Software Foundation, either version 3 of the
//  License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful, but
//  WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  GNU Lesser General Public License for more details.
//
//  You should have received a copy of the GNU Lesser General Public
//  License along with this program.  If not, see
//  <http://www.gnu.org/licenses/>
//

#ifndef SOURCEEDITORWINDOW_H
#define SOURCEEDITORWINDOW_H

#include <QMainWindow>
#include <cstdio>
#include <ParserContext.h>

namespace Ui {
  class SourceEditorWindow;
}

class RZMHighLighter;
class QLabel;
class QTextEdit;

class SourceEditorParserContext : public RZ::ParserContext {
  std::string m_source;
  int m_pos = 0;

public:
  SourceEditorParserContext(RZ::Recipe *recipe, QTextEdit *edit);
  virtual int read() override;
};

class SourceEditorWindow : public QMainWindow
{
  Q_OBJECT

  QLabel         *m_lineLabel = nullptr;
  QLabel         *m_colLabel  = nullptr;
  std::string     m_fileName;
  QString         m_path;

  bool            m_notifyingError = false;
  RZMHighLighter *m_highlighter = nullptr;
  std::string     m_original;
  bool            m_changed = false;

  void connectAll();
  void notifyChanged();
  void setOriginal(QByteArray const &);
  bool writeTo(QString const &);

public:
  explicit SourceEditorWindow(QWidget *parent = nullptr);

  void refreshUi();
  void loadFromFp(FILE *fp);
  void setFileName(std::string const &);
  void setPath(QString const &);
  void reloadIfUnchanged();
  SourceEditorParserContext *makeParserContext(RZ::Recipe *);
  void highlightError(std::string const &, int, int, std::string const &);
  ~SourceEditorWindow() override;

signals:
  void build();

public slots:
  void onCursorChanged();
  void onTextEditChanged();
  void onUndoAll();
  void onSave();
  void onSaveAs();
  void onUndo();
  void onRedo();
  void onUndoAvailable(bool);
  void onRedoAvailable(bool);

private:
  Ui::SourceEditorWindow *ui;
};

#endif // SOURCEEDITORWINDOW_H
