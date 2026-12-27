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

#include "SourceEditorWindow.h"
#include "ui_SourceEditorWindow.h"
#include "RZMHighLighter.h"
#include <QLabel>
#include <QMessageBox>
#include <QTextCharFormat>
#include <QFile>
#include <QFileDialog>
#include <QSaveFile>
#include "GUIHelpers.h"

SourceEditorParserContext::SourceEditorParserContext(
    RZ::Recipe *recipe,
    QTextEdit *edit) : RZ::ParserContext(recipe)
{
  m_source = edit->toPlainText().toStdString();
}

int
SourceEditorParserContext::read()
{
  if (m_pos >= m_source.size())
    return -1;

  // As fgetc() does: non-ASCII characters must not become negative
  return static_cast<unsigned char>(m_source[m_pos++]);
}

SourceEditorWindow::SourceEditorWindow(QWidget *parent) :
  QMainWindow(parent),
  ui(new Ui::SourceEditorWindow)
{
  QFont font;

  font.setFamily("Cascadia Mono PL");
  font.setFixedPitch(true);
  font.setPointSize(10);

  ui->setupUi(this);

  m_lineLabel = new QLabel();
  m_colLabel = new QLabel();

  m_lineLabel->setMinimumWidth(64);
  m_colLabel->setMinimumWidth(64);

  ui->statusbar->addPermanentWidget(m_lineLabel);
  ui->statusbar->addPermanentWidget(m_colLabel);

  ui->sourceTextEdit->setFont(font);
  ui->sourceTextEdit->setUndoRedoEnabled(true);

  m_highlighter = new RZMHighLighter(ui->sourceTextEdit->document());

  QTextCharFormat fmt;

  auto pal = ui->sourceTextEdit->palette();

  fmt.setForeground(pal.text().color());
  fmt.setBackground(pal.base().color());

  m_highlighter->defineFormat("identifier", fmt);
  m_highlighter->defineFormat("background", fmt);

  // Is this a dark theme?
  if (pal.base().color().value() < 64) {
    fmt.setForeground(QColor("#8FF0A4"));
    fmt.setFontWeight(QFont::Normal);
    m_highlighter->defineFormat("datatype", fmt);

    fmt.setForeground(QColor("#99C1F1"));
    fmt.setFontWeight(QFont::Bold);
    fmt.setFontWeight(QFont::Normal);
    m_highlighter->defineFormat("keyword", fmt);

    fmt.setForeground(QColor("#DC8ADD"));
    fmt.setFontWeight(QFont::Normal);
    m_highlighter->defineFormat("constant", fmt);

    fmt.setForeground(QColor("#F66151"));
    fmt.setFontWeight(QFont::Bold);
    m_highlighter->defineFormat("string", fmt);

    fmt.setForeground(pal.text().color());
    fmt.setBackground(QColor("#C01C28"));
    fmt.setFontWeight(QFont::Normal);
    m_highlighter->defineFormat("error", fmt);
  }

  m_highlighter->rehighlight();

  connectAll();
}

void
SourceEditorWindow::connectAll()
{
  connect(
        ui->sourceTextEdit,
        SIGNAL(cursorPositionChanged()),
        this,
        SLOT(onCursorChanged()));

  connect(
        ui->sourceTextEdit,
        SIGNAL(undoAvailable(bool)),
        this,
        SLOT(onUndoAvailable(bool)));

  connect(
        ui->sourceTextEdit,
        SIGNAL(redoAvailable(bool)),
        this,
        SLOT(onRedoAvailable(bool)));


  connect(
        ui->actionBuildModel,
        SIGNAL(triggered(bool)),
        this,
        SIGNAL(build()));

  connect(
        ui->sourceTextEdit,
        SIGNAL(textChanged()),
        this,
        SLOT(onTextEditChanged()));

  connect(
        ui->actionUndo,
        SIGNAL(triggered(bool)),
        this,
        SLOT(onUndo()));

  connect(
        ui->actionRedo,
        SIGNAL(triggered(bool)),
        this,
        SLOT(onRedo()));

  connect(
        ui->actionReload,
        SIGNAL(triggered(bool)),
        this,
        SLOT(onUndoAll()));

  connect(
        ui->actionSave,
        SIGNAL(triggered(bool)),
        this,
        SLOT(onSave()));

  connect(
        ui->actionSaveAs,
        SIGNAL(triggered(bool)),
        this,
        SLOT(onSaveAs()));
}

void
SourceEditorWindow::refreshUi()
{
  if (m_changed) {
    setWindowTitle("Source editor - " + QString::fromStdString(m_fileName) + " [changed]");
  } else {
    setWindowTitle("Source editor - " + QString::fromStdString(m_fileName));
  }

  ui->actionUndo->setEnabled(ui->sourceTextEdit->document()->isUndoAvailable());
  ui->actionRedo->setEnabled(ui->sourceTextEdit->document()->isRedoAvailable());
  ui->actionReload->setEnabled(ui->sourceTextEdit->document()->isUndoAvailable());
}

void
SourceEditorWindow::setFileName(std::string const &fileName)
{
  m_fileName = fileName;
  refreshUi();
}

void
SourceEditorWindow::loadFromFp(FILE *fp)
{
  off_t curr = ftell(fp);
  std::vector<char> buffer;
  QByteArray contents;
  size_t size;

  buffer.resize(4096);

  fseek(fp, 0, SEEK_SET);

  while (!feof(fp)) {
    size = fread(buffer.data(), sizeof(char), buffer.size(), fp);
    if (size == 0)
      break;
    contents.append(buffer.data(), static_cast<qsizetype>(size));
  }

  fseek(fp, curr, SEEK_SET);

  setOriginal(contents);
}

static QString
decodeSource(QByteArray const &contents)
{
  // Decode the file as a whole, so that no multi-byte character is split
  QString text = QString::fromUtf8(contents);

  // Not UTF-8. Latin-1 maps every byte to a character: nothing is lost.
  if (text.toUtf8() != contents)
    text = QString::fromLatin1(contents);

  return text;
}

void
SourceEditorWindow::setOriginal(QByteArray const &contents)
{
  m_original = contents.toStdString();

  ui->sourceTextEdit->setPlainText(decodeSource(contents));
  ui->sourceTextEdit->document()->clearUndoRedoStacks();

  m_changed = false;

  refreshUi();
}

void
SourceEditorWindow::setPath(QString const &path)
{
  m_path = path;
}

void
SourceEditorWindow::reloadIfUnchanged()
{
  QFile file(m_path);

  if (!m_changed && file.open(QIODevice::ReadOnly))
    setOriginal(file.readAll());
}

bool
SourceEditorWindow::writeTo(QString const &path)
{
  QByteArray contents = ui->sourceTextEdit->toPlainText().toUtf8();
  QSaveFile file(path); // Leaves the previous file untouched on error

  file.setDirectWriteFallback(true);

  if (!file.open(QIODevice::WriteOnly)
      || file.write(contents) != contents.size()
      || !file.commit()) {
    QMessageBox::critical(
          this,
          "Save model source",
          "Cannot save " + path + ": " + file.errorString());
    return false;
  }

  return true;
}

void
SourceEditorWindow::highlightError(
    std::string const &file,
    int line,
    int character,
    std::string const &error)
{
  if (file == m_fileName) {
    m_notifyingError = true;
    ui->statusbar->showMessage(
          QString::asprintf(
          "%s: line %d, character %d: %s",
          file.c_str(),
          line + 1,
          character,
          error.c_str()));
    m_highlighter->highlightError(line);
    QTextCursor cursor(ui->sourceTextEdit->document()->findBlockByLineNumber(line));
    cursor.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, character - 1);
    ui->sourceTextEdit->setTextCursor(cursor);
    ui->sourceTextEdit->setFocus();
    m_notifyingError = false;
  }
}

SourceEditorParserContext *
SourceEditorWindow::makeParserContext(RZ::Recipe *recipe)
{
  return new SourceEditorParserContext(recipe, ui->sourceTextEdit);
}

SourceEditorWindow::~SourceEditorWindow()
{
  delete ui;
}

void
SourceEditorWindow::notifyChanged()
{
  if (!m_changed) {
    m_changed = true;
    refreshUi();
  }
}

/////////////////////////////////// Slots /////////////////////////////////////
void
SourceEditorWindow::onCursorChanged()
{
  QTextCursor cursor = ui->sourceTextEdit->textCursor();
  int y = cursor.blockNumber() + 1;
  int x = cursor.columnNumber() + 1;

  m_lineLabel->setText(QString::asprintf("Line: %d", y));
  m_colLabel->setText(QString::asprintf("Col: %d", x));
}

void
SourceEditorWindow::onTextEditChanged()
{
  if (!m_notifyingError) {
    m_highlighter->highlightError(-1);
    ui->statusbar->clearMessage();
    ui->actionUndo->setEnabled(ui->sourceTextEdit->document()->isUndoAvailable());
    ui->actionRedo->setEnabled(ui->sourceTextEdit->document()->isRedoAvailable());
    ui->actionReload->setEnabled(ui->sourceTextEdit->document()->isUndoAvailable());
    notifyChanged();
  }
}

void
SourceEditorWindow::onUndo()
{
  ui->sourceTextEdit->undo();
}

void
SourceEditorWindow::onRedo()
{
  ui->sourceTextEdit->redo();
}

void
SourceEditorWindow::onUndoAvailable(bool b)
{
  ui->actionUndo->setEnabled(b);
}

void
SourceEditorWindow::onRedoAvailable(bool b)
{
  ui->actionRedo->setEnabled(b);
}

void
SourceEditorWindow::onUndoAll()
{
  if (m_changed) {
    auto response = QMessageBox::question(
          this,
          "Reload original file",
          "Reloading the original file will clear the undo history. Are you sure?",
          QMessageBox::Yes | QMessageBox::No,
          QMessageBox::No);
    if (response != QMessageBox::Yes)
      return;
  }

  setOriginal(QByteArray::fromStdString(m_original));
}

void
SourceEditorWindow::onSave()
{
  QFile current(m_path);

  // Do not discard silently changes made by another program
  if (current.open(QIODevice::ReadOnly)
      && current.readAll().toStdString() != m_original) {
    auto response = QMessageBox::question(
          this,
          "Save model source",
          "The file has changed on disk since it was loaded. Overwrite it?",
          QMessageBox::Yes | QMessageBox::No,
          QMessageBox::No);
    if (response != QMessageBox::Yes)
      return;
  }

  current.close();

  if (writeTo(m_path)) {
    m_original = ui->sourceTextEdit->toPlainText().toStdString();
    m_changed  = false;
    refreshUi();
  }
}

void
SourceEditorWindow::onSaveAs()
{
  QString path = QFileDialog::getSaveFileName(
        this,
        "Save a copy",
        m_path,
        "RayZaler model files (*.rzm);;All files (*)");

  if (!path.isEmpty())
    writeTo(path);
}
