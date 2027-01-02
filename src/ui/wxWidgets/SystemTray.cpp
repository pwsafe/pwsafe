/*
 * Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
 * All rights reserved. Use of the code is allowed under the
 * Artistic License 2.0 terms, as specified in the LICENSE file
 * distributed with this code, or available from
 * http://www.opensource.org/licenses/artistic-license-2.0.php
 */

/** \file SystemTray.cpp
 *
 */

#include <wx/wxprec.h>

#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#ifdef __WXMSW__
#include <wx/msw/msvcrt.h>
#endif

#include <wx/menu.h>

#include "core/PWSprefs.h"

#include "PasswordSafeFrame.h"
#include "SetDatabaseIdDlg.h"
#include "SystemTray.h"
#include "SystemTrayMenuId.h"
#include "wxUtilities.h"

#include "graphics/tray.xpm"
#include "graphics/locked_tray.xpm"
#include "graphics/unlocked_tray.xpm"
#include "graphics/about.xpm"
#include "graphics/exit.xpm"
#include "graphics/lock.xpm"
#include "graphics/unlock.xpm"

#include "graphics/toolbar/new/copypassword.xpm"
#include "graphics/toolbar/new/copyuser.xpm"
#include "graphics/toolbar/new/copynotes.xpm"
#include "graphics/toolbar/new/copyauthcode.xpm"
#include "graphics/toolbar/new/clearclipboard.xpm"
#include "graphics/toolbar/new/autotype.xpm"
#include "graphics/toolbar/new/browseurl.xpm"
#include "graphics/toolbar/new/browseurlplus.xpm"
#include "graphics/toolbar/new/sendemail.xpm"
#include "graphics/toolbar/new/delete.xpm"
#include "graphics/toolbar/new/close.xpm"

// Classic icons currently not used
//#include "./graphics/toolbar/classic/copypassword.xpm"
//#include "./graphics/toolbar/classic/copyuser.xpm"
//#include "./graphics/toolbar/classic/copynotes.xpm"
//#include "./graphics/toolbar/classic/clearclipboard.xpm"
//#include "./graphics/toolbar/classic/autotype.xpm"
//#include "./graphics/toolbar/classic/browseurl.xpm"
//#include "./graphics/toolbar/classic/browseurlplus.xpm"
//#include "./graphics/toolbar/classic/sendemail.xpm"
//#include "./graphics/toolbar/classic/delete.xpm"
//#include "./graphics/toolbar/classic/close.xpm"

BEGIN_EVENT_TABLE( SystemTray, wxTaskBarIcon )
  EVT_MENU( ID_SYSTRAY_RESTORE, SystemTray::OnSysTrayMenuItem )
  EVT_MENU( ID_SYSTRAY_LOCK,    SystemTray::OnSysTrayMenuItem )
  EVT_MENU( ID_SYSTRAY_UNLOCK,  SystemTray::OnSysTrayMenuItem )
  EVT_MENU( wxID_EXIT,          SystemTray::OnSysTrayMenuItem )
  EVT_MENU( wxID_ICONIZE_FRAME, SystemTray::OnSysTrayMenuItem )
  EVT_MENU( ID_CLEARCLIPBOARD,  SystemTray::OnSysTrayMenuItem )
  EVT_MENU( ID_SETDATABASEID,   SystemTray::OnSysTrayMenuItem )
  EVT_MENU( wxID_ABOUT,         SystemTray::OnSysTrayMenuItem )
  EVT_MENU( wxID_CLOSE,         SystemTray::OnSysTrayMenuItem )
  EVT_MENU( ID_SYSTRAY_CLEAR_RUE,  SystemTray::OnSysTrayMenuItem )
  EVT_MENU_RANGE(MIN_RUE_COMMAND_ID, MAX_RUE_COMMAND_ID, SystemTray::OnSysTrayMenuItem )
  EVT_TASKBAR_LEFT_DCLICK( SystemTray::OnTaskBarLeftDoubleClick )
END_EVENT_TABLE()

SystemTray::SystemTray(PasswordSafeFrame* frame) : m_TrayIconWithOverlay(false),
                                                   m_DatabaseID(0),
                                                   m_LockedDatabaseIdColor(*wxYELLOW),
                                                   m_UnlockedDatabaseIdColor(*wxYELLOW),
                                                   m_IconClosed(tray_xpm),
                                                   m_IconUnlocked(unlocked_tray_xpm),
                                                   m_IconLocked(locked_tray_xpm),
                                                   m_frame(frame),
                                                   m_status(TrayStatus::CLOSED)
{
}

void SystemTray::SetTrayStatus(TrayStatus status)
{
  if (m_inSetTrayStatus)
    return;
  m_inSetTrayStatus = true;

  m_status = status;

  if (IsTaskBarIconAvailable() && PWSprefs::GetInstance()->GetPref(PWSprefs::UseSystemTray)) {
     switch(status) {
       case TrayStatus::CLOSED:
         SetIcon(m_IconClosed, wxTheApp->GetAppName());
         break;

       case TrayStatus::UNLOCKED:
         SetIcon(m_TrayIconWithOverlay ? m_IconUnlockedWithID : m_IconUnlocked, m_frame->GetCurrentSafe());
         break;

       case TrayStatus::LOCKED:
         SetIcon(m_TrayIconWithOverlay ? m_IconLockedWithID : m_IconLocked, m_frame->GetCurrentSafe());
         break;

       default:
         break;
     }
  }

  m_inSetTrayStatus = false;
}

wxMenu* SystemTray::RepopulateMenu(wxMenu* menu)
{
  if (!menu) {
    menu = new wxMenu;
  } else {
    while (menu->GetMenuItemCount() > 0)
      menu->Destroy(menu->FindItemByPosition(0));
  }

  switch (m_status) {
    case TrayStatus::UNLOCKED:
        menu->Append(ID_SYSTRAY_LOCK, _("&Lock"))->SetBitmap(wxBitmap(lock_xpm));
      break;

    case TrayStatus::LOCKED:
        menu->Append(ID_SYSTRAY_UNLOCK, _("&Unlock"))->SetBitmap(wxBitmap(unlock_xpm));
        break;

    case TrayStatus::CLOSED:
        menu->Append(wxID_NONE, _("No Password Database Open"));
        break;

    default:
        break;

  }

  if (m_status != TrayStatus::CLOSED) {
    menu->AppendSeparator();
    menu->Append(wxID_CLOSE, _("&Close"))->SetBitmap(wxBitmap(close_xpm));
    menu->Enable(wxID_CLOSE, m_frame->CanCloseDialogs());
    wxMenuItem* recentHistory = menu->AppendSubMenu(GetRecentHistory(), _("&Recent Entries History"));
    // Don't allow clearing the list without unlocking the database
    recentHistory->Enable(m_status == TrayStatus::UNLOCKED);
  }

  menu->AppendSeparator();
  menu->Append(wxID_ICONIZE_FRAME, _("&Minimize"));
  menu->Append(ID_SYSTRAY_RESTORE, _("&Restore"));
  menu->AppendSeparator();
  menu->Append(ID_SETDATABASEID, _("Set Database &ID"));
  menu->AppendSeparator();
  menu->Append(ID_CLEARCLIPBOARD,  _("&Clear Clipboard"))->SetBitmap(wxBitmap(clearclipboard_xpm));
  menu->Append(wxID_ABOUT,         _("&About Password Safe..."))->SetBitmap(wxBitmap(about_xpm));
  menu->AppendSeparator();
  menu->Append(wxID_EXIT, _("&Exit"))->SetBitmap(wxBitmap(exit_xpm));
  menu->Enable(wxID_EXIT, m_frame->CanCloseDialogs());
  if (!m_frame->IsShown())
    menu->Enable(wxID_ICONIZE_FRAME, false);

  return menu;
}

//virtual
wxMenu* SystemTray::CreatePopupMenu()
{
  // Reached on right-click when there's no AppIndicator/SNI backend (e.g.
  // wxUSE_APPINDICATOR isn't even compiled in, as on stock Fedora 42's
  // wx 3.2). See the comment in OnSysTrayMenuItem() re: self-healing a
  // stale icon; safe here since, unlike GetPopupMenu(), this isn't also
  // called internally by SetIcon() on every SetTrayStatus().
  SetTrayStatus(m_status);

  wxMenu* menu = RepopulateMenu(nullptr);

  // when there are active modal dialogs, we need to reparent menu, so it could process context menu events
  // "fix" for https://github.com/wxWidgets/wxWidgets/blob/v3.0.5/src/gtk/menu.cpp#L49
  //
  // However, this causes problems on macOS. Several SystemTray menu items lead to a crash.
  // Without it, the menu is simply grayed-out while a modal dialog is up; consistent
  // with the wxWidgets taskbar sample program.
#ifndef __WXOSX__
  wxTopLevelWindow *parent = m_frame->GetTopWindow();
  if (parent) {
    menu->SetEventHandler(this);
    parent->PopupMenu(menu, wxPoint(-1, -1));
    return nullptr;
  }
#endif
  return menu;
}

#if wxUSE_APPINDICATOR
//virtual
wxMenu* SystemTray::GetPopupMenu()
{
  // Called by wx's AppIndicator/SNI backend on every SetTrayStatus() call
  // (not just clicks) to obtain the persistent menu kept attached to the
  // indicator; the returned menu is never destroyed by wx, so it must be
  // the same instance reused/repopulated rather than a fresh one each
  // time. Deliberately does not go through CreatePopupMenu(), whose
  // reparent-and-display-now logic exists only for actual click handling.
  //
  // Also deliberately does not re-run SetTrayStatus() the way the other
  // handlers do to self-heal a stale icon: this is called *from inside*
  // SetIcon() itself (via SetTrayStatus() -> SetIcon() -> here), so doing
  // so would recurse (m_inSetTrayStatus guards against that actually
  // happening, but it's not a reason to add the call - see below). It's
  // also moot here either way - opening the menu under this backend never
  // reaches this method in the first place (the shell renders it from a
  // one-time D-Bus export, with no callback into the app), so there's no
  // interaction to catch.
  m_sniMenu = RepopulateMenu(m_sniMenu);
  return m_sniMenu;
}
#endif

wxMenu* SystemTray::GetRecentHistory()
{
  //Must be on the heap.  wxWidgets will delete it
  wxMenu* menu = new wxMenu;

  menu->Append(ID_SYSTRAY_CLEAR_RUE, _("&Clear Recent History"));
  menu->Append(ID_TRAYRECENT_ENTRY_HELP1, _("Note: Entry format is «Group» «Title» «Username»"));
  menu->Append(ID_TRAYRECENT_ENTRY_HELP2, _("Note: Empty fields are shown as « »"));
  menu->AppendSeparator();

  menu->Enable(ID_TRAYRECENT_ENTRY_HELP1, false);
  menu->Enable(ID_TRAYRECENT_ENTRY_HELP2, false);

  std::vector<RUEntryData> menulist;
  m_frame->GetAllMenuItemStrings(menulist);

  menu->Enable(ID_SYSTRAY_CLEAR_RUE, !menulist.empty());

  for (size_t idx = 0; idx < menulist.size(); ++idx) {
    if (menulist[idx].pci && !menulist[idx].string.empty()) {
      menu->AppendSubMenu(SetupRecentEntryMenu(menulist[idx].pci, idx), towxstring(menulist[idx].string));
    }
  }

  return menu;
}

wxMenu* SystemTray::SetupRecentEntryMenu(const CItemData* pci, size_t idx)
{
  wxASSERT(pci);

  wxMenu* menu = new wxMenu;

  menu->Append(MakeCommandId(RUE_COPYPASSWORD, idx), _("&Copy Password to clipboard"))->SetBitmap(wxBitmap(copypassword_xpm));

  if (!pci->IsUserEmpty())
    menu->Append(MakeCommandId(RUE_COPYUSERNAME, idx), _("Copy &Username to clipboard"))->SetBitmap(wxBitmap(copyuser_xpm));

  if (!pci->IsNotesEmpty())
    menu->Append(MakeCommandId(RUE_COPYNOTES, idx), _("Copy &Notes to clipboard"))->SetBitmap(wxBitmap(copynotes_xpm));

  auto totpItem = m_frame->GetCore().GetCredentialEntry(pci);
  if (totpItem != nullptr && totpItem->HasTwoFactorKey())
    menu->Append(MakeCommandId(RUE_COPYAUTHCODE, idx), _("Copy Aut&h Code to clipboard"))->SetBitmap(wxBitmap(copyauthcode_xpm));

  menu->Append(MakeCommandId(RUE_AUTOTYPE, idx), _("Perform Auto&Type"))->SetBitmap(wxBitmap(autotype_xpm));

  if (!pci->IsURLEmpty() && !pci->IsURLEmail())
    menu->Append(MakeCommandId(RUE_COPYURL, idx), _("Copy URL to clipboard"));

  if (!pci->IsEmailEmpty() || (!pci->IsURLEmpty() && pci->IsURLEmail()))
    menu->Append(MakeCommandId(RUE_COPYEMAIL, idx), _("Copy email to clipboard"));

  if (!pci->IsURLEmpty() && !pci->IsURLEmail()) {
    menu->Append(MakeCommandId(RUE_BROWSE, idx), _("&Browse to URL"))->SetBitmap(wxBitmap(browseurl_xpm));
    menu->Append(MakeCommandId(RUE_BROWSEAUTOTYPE, idx), _("Browse to URL + &Autotype"))->SetBitmap(wxBitmap(browseurlplus_xpm));
  }

  if (!pci->IsEmailEmpty() || (!pci->IsURLEmpty() && pci->IsURLEmail()))
    menu->Append(MakeCommandId(RUE_SENDEMAIL, idx), _("&Send email"))->SetBitmap(wxBitmap(sendemail_xpm));

  if (!pci->IsRunCommandEmpty())
    menu->Append(MakeCommandId(RUE_RUNCOMMAND, idx), _("&Run Command"));

  menu->Append(MakeCommandId(RUE_DELETERUEENTRY, idx), _("&Delete from Recent Entry List"))->SetBitmap(wxBitmap(delete_xpm));

  return menu;
}

void SystemTray::RefreshMenu()
{
#if wxUSE_APPINDICATOR
  // The desktop shows a copy of the menu that's only updated by SetIcon();
  // elsewhere the menu is created anew each time it's opened.
  SetTrayStatus(m_status);
#endif
}

void SystemTray::OnSysTrayMenuItem(wxCommandEvent& evt)
{
  EventHandlerDisabler ehd(this);

  // IsTaskBarIconAvailable() can transiently report false (e.g. while the
  // screen is DPMS-blanked), which makes SetTrayStatus() skip SetIcon()
  // and leave the icon/menu stale once availability returns, since nothing
  // else re-triggers a repaint. Re-run it here so the icon self-heals the
  // next time the user actually interacts with it, without polling.
  SetTrayStatus(m_status);

  const int id = evt.GetId();
  if (IsRUECommand(id)) {
    RUEOperation opn = GetRUEOperation(id);
    if (opn == RUE_DELETERUEENTRY) {
      m_frame->DeleteRUEntry(GetRUEIndex(id));
    }
    else {
      wxCommandEvent cmd(evt.GetEventType(), GetFrameCommandId(opn));
      cmd.SetExtraLong(id);
      m_frame->GetEventHandler()->ProcessEvent(cmd);
    }
  }
  else {
    switch(id) {
      case wxID_EXIT:
      case ID_CLEARCLIPBOARD:
      case wxID_ABOUT:
      case wxID_CLOSE:
        m_frame->GetEventHandler()->ProcessEvent(evt);
        break;
      case ID_SETDATABASEID:
        ShowSetDatabaseIdDialog();
        break;
      default:
        wxTheApp->CallAfter([this, id](){ ProcessSysTrayMenuItem(id); });
        break;
    }
  }
}

void SystemTray::ShowSetDatabaseIdDialog()
{
  DestroyWrapper<SetDatabaseIdDlg> dialogWrapper(m_frame);
  auto dialog = dialogWrapper.Get();

  dialog->SetDatabaseID(m_DatabaseID);
  dialog->SetLockedDatabaseIdColor(m_LockedDatabaseIdColor);
  dialog->SetUnlockedDatabaseIdColor(m_UnlockedDatabaseIdColor);
  dialog->UpdateSampleBitmaps();

  if (dialog->ShowModal() != wxID_OK) {
    return;
  }

  m_DatabaseID = dialog->GetDatabaseID();
  m_LockedDatabaseIdColor = dialog->GetLockedDatabaseIdColor();
  m_UnlockedDatabaseIdColor = dialog->GetUnlockedDatabaseIdColor();

  if (m_DatabaseID < 1) {
    m_TrayIconWithOverlay = false;
  }
  else {
    m_TrayIconWithOverlay = true;
    auto trayIconOverlayText = wxString::Format(wxT("%i"), m_DatabaseID);
    m_IconUnlockedWithID = CreateIconWithOverlay(m_IconUnlocked, m_UnlockedDatabaseIdColor, trayIconOverlayText);
    m_IconLockedWithID = CreateIconWithOverlay(m_IconLocked, m_LockedDatabaseIdColor, trayIconOverlayText);
  }

  SetTrayStatus(m_status);
}

void SystemTray::ProcessSysTrayMenuItem(int itemId)
{
  switch(itemId) {
    case ID_SYSTRAY_RESTORE:
      m_frame->UnlockSafe(true, false); // true => restore UI
      break;

    case ID_SYSTRAY_LOCK:
      m_frame->HideUI(true);
      break;

    case ID_SYSTRAY_UNLOCK:
#ifdef __WXOSX__
      // The intent of this menu option is to unlock the DB without restoring the window.
      // On macOS, an empty window frame appears with no UI elements.
      // I couldn't find a way to suppress the window frame, so the workaround is to
      // go ahead and fully restore the UI.  If a better way is found, this ifdef can be removed.
      m_frame->UnlockSafe(true, false); // true => restore UI
#else
      m_frame->UnlockSafe(false, false); // false => don't restore UI
#endif
      break;

    case ID_SYSTRAY_CLEAR_RUE:
      m_frame->ClearRUEList();
      break;

    case wxID_ICONIZE_FRAME:
      m_frame->Iconize();
      break;

    default:
      break;
  }
}

void SystemTray::OnTaskBarLeftDoubleClick(wxTaskBarIconEvent& WXUNUSED(evt))
{
  // See the comment in OnSysTrayMenuItem() re: self-healing a stale icon.
  SetTrayStatus(m_status);

  wxTheApp->CallAfter([this](){ ProcessSysTrayMenuItem(ID_SYSTRAY_RESTORE); });
}
