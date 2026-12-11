// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 sbkong
#include "core/routine/lickfile.h"
#include "generated/actionids.h"
#include "ui/routine/licklibrary.h"
#include "ui/routine/routinesession.h"
#include "ui/shell/actionregistry.h"
#include "ui/shell/shell.h"

#include <QFileDialog>
#include <QMessageBox>
#include <QPushButton>

// The lick module's two actions (docs/features/lick.md section 3): routine.lick.import registers files from the
// file dialog (dropping them on the window while the lick module is up does the same, shelldrop.cpp), and
// routine.lick.remove deletes the current lick after the loss dialog (one of the three dialogs the app has).
namespace cc::ui
{

using action::Id;

namespace
{

constexpr const char *lickModuleId = "06";

} // namespace

void Shell::wireLicks()
{
    connect(m_licks, &LickLibrary::failed, this, &Shell::showStatus);
    connect(m_actions->action(Id::RoutineLickImport), &QAction::triggered, this, [this] {
        const QStringList chosen = QFileDialog::getOpenFileNames(this,
                                                                 tr("릭 등록"),
                                                                 QString(),
                                                                 tr("릭 (*.gp *.musicxml *.xml);;모든 파일 (*)"));
        std::vector<std::filesystem::path> files;
        for (const QString &file : chosen) {
            files.emplace_back(file.toStdWString());
        }
        registerLicks(files);
    });
    connect(m_actions->action(Id::RoutineLickRemove), &QAction::triggered, this, &Shell::removeCurrentLick);
}

/// The files into the lick folder, the lick module on screen, the count in the status line.
void Shell::registerLicks(const std::vector<std::filesystem::path> &files)
{
    if (files.empty()) {
        return;
    }
    const int added = m_licks->registerFiles(files);
    if (added == 0) {
        return; // every file was refused: the reason is already in the status line
    }
    m_session->setModule(lickModuleId);
    showStatus(tr("릭 등록 · %1개").arg(added));
}

bool Shell::takesLickDrop(const std::filesystem::path &file) const
{
    return m_active == workspace::Id::Routine && m_session->state().moduleId == lickModuleId
        && routine::isLickFile(file);
}

void Shell::removeCurrentLick()
{
    const routine::Lick *lick = m_licks->current();
    if (lick == nullptr) {
        return;
    }
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setText(tr("'%1' 릭을 삭제할까요?").arg(QString::fromStdString(lick->name)));
    box.setInformativeText(tr("삭제한 릭은 복구할 수 없습니다. 원본 파일은 삭제하지 않습니다."));
    const QPushButton *remove = box.addButton(tr("삭제"), QMessageBox::DestructiveRole);
    box.setDefaultButton(box.addButton(tr("취소"), QMessageBox::RejectRole));
    box.exec();
    if (box.clickedButton() == remove) {
        m_licks->removeCurrent();
    }
}

} // namespace cc::ui
