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
// The rhythm module (docs/features/rhythm.md) has the same two over its own folder: routine.rhythm.import / remove.
namespace cc::ui
{

using action::Id;

namespace
{

constexpr const char *lickModuleId = "06";
constexpr const char *rhythmModuleId = "07";

} // namespace

void Shell::wireLicks()
{
    for (LickLibrary *library : {m_licks, m_rhythms}) {
        const bool rhythm = library->kind() == routine::PhraseKind::Rhythm;
        connect(library, &LickLibrary::failed, this, &Shell::showStatus);
        connect(m_actions->action(rhythm ? Id::RoutineRhythmImport : Id::RoutineLickImport),
                &QAction::triggered,
                this,
                [this, library] {
                    choosePhraseFiles(*library);
                });
        connect(m_actions->action(rhythm ? Id::RoutineRhythmRemove : Id::RoutineLickRemove),
                &QAction::triggered,
                this,
                [this, library] {
                    removeCurrentPhrase(*library);
                });
    }
}

/// The file dialog of 등록…: any number of score files, registered into the library.
void Shell::choosePhraseFiles(LickLibrary &library)
{
    const bool rhythm = library.kind() == routine::PhraseKind::Rhythm;
    const QStringList chosen = QFileDialog::getOpenFileNames(this,
                                                             rhythm ? tr("리듬 등록") : tr("릭 등록"),
                                                             QString(),
                                                             rhythm ? tr("리듬 (*.gp *.musicxml *.xml);;모든 파일 (*)")
                                                                    : tr("릭 (*.gp *.musicxml *.xml);;모든 파일 (*)"));
    std::vector<std::filesystem::path> files;
    for (const QString &file : chosen) {
        files.emplace_back(file.toStdWString());
    }
    registerPhrases(library, files);
}

/// The files into the library's folder, its module on screen, the count in the status line.
void Shell::registerPhrases(LickLibrary &library, const std::vector<std::filesystem::path> &files)
{
    if (files.empty()) {
        return;
    }
    const int added = library.registerFiles(files);
    if (added == 0) {
        return; // every file was refused: the reason is already in the status line
    }
    const bool rhythm = library.kind() == routine::PhraseKind::Rhythm;
    m_session->setModule(rhythm ? rhythmModuleId : lickModuleId);
    showStatus(rhythm ? tr("리듬 등록 · %1개").arg(added) : tr("릭 등록 · %1개").arg(added));
}

/// Files dropped on the window go to the module on screen when it keeps registered content (shelldrop.cpp).
void Shell::registerLicks(const std::vector<std::filesystem::path> &files)
{
    registerPhrases(m_session->onRhythm() ? *m_rhythms : *m_licks, files);
}

bool Shell::takesLickDrop(const std::filesystem::path &file) const
{
    return m_active == workspace::Id::Routine && m_session->onPhrase() && routine::isLickFile(file);
}

void Shell::removeCurrentPhrase(LickLibrary &library)
{
    const routine::Lick *lick = library.current();
    if (lick == nullptr) {
        return;
    }
    const bool rhythm = library.kind() == routine::PhraseKind::Rhythm;
    const QString name = QString::fromStdString(lick->name);
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setText(rhythm ? tr("리듬 '%1'을 삭제할까요?").arg(name) : tr("'%1' 릭을 삭제할까요?").arg(name));
    box.setInformativeText(rhythm ? tr("삭제한 리듬은 복구할 수 없습니다. 원본 파일은 삭제하지 않습니다.")
                                  : tr("삭제한 릭은 복구할 수 없습니다. 원본 파일은 삭제하지 않습니다."));
    const QPushButton *remove = box.addButton(tr("삭제"), QMessageBox::DestructiveRole);
    box.setDefaultButton(box.addButton(tr("취소"), QMessageBox::RejectRole));
    box.exec();
    if (box.clickedButton() == remove) {
        library.removeCurrent();
    }
}

} // namespace cc::ui
