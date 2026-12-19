/*
 * Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
 * All rights reserved. Use of the code is allowed under the
 * Artistic License 2.0 terms, as specified in the LICENSE file
 * distributed with this code, or available from
 * http://www.opensource.org/licenses/artistic-license-2.0.php
 */

/** \file Clipboard.cpp
 *
 */

// For compilers that support precompilation, includes "wx/wx.h".
#include <wx/wxprec.h>

#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/clipbrd.h>
#include <wx/dataobj.h>

/*

  NOTE: In VS2013 wxWidgets 3.0.x builds:
    Both <wx/clipbrd.h> & <wx/dataobj.h> cause 51 warnings about using unsecure
    versions of standard calls, such as 'wcscpy' instead of 'wcscpy_s', if any
    previously included header file includes <string> even though pre-processor
    variables _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES and
    _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES_COUNT are defined.

    The solution is to ensure that any header files containing <string>, e.g.
    "core/StringX.h", are placed after these two wxWidgets include statements.

  This issue did not occur with wxWidgets 2.8.12.

  For this reason, "Clipboard.h", which includes "core/StringX.h" that also includes
  <string>, is placed here after <wx/clipbrd.h> & <wx/dataobj.h>.

*/

#include "Clipboard.h"
#ifdef __WXMSW__
#include <wx/msw/msvcrt.h>
#endif

#include "wxUtilities.h"

#if defined(__WXGTK__)
#include <gtk/gtk.h>
#endif

#if defined(__UNIX__) && !defined(__WXOSX__)
#include <atomic>

namespace {
// True while the data object we gave to wxTheClipboard still exists, i.e.
// while we still own the clipboard. wxGTK deletes that object when another
// application takes the clipboard (GTK's selection-clear, which on Wayland
// comes from the compositor cancelling our data source, with or without
// keyboard focus), as well as when we clear or replace it ourselves.
// A plain flag rather than a Clipboard member: the destructor may run while
// ClearCBData() holds m_clipboardMutex, and after Clipboard is deleted.
std::atomic<bool> s_ownClipboardData{false};

class OwnedTextDataObject : public wxTextDataObjectEx {
public:
  explicit OwnedTextDataObject(const wxString &text) : wxTextDataObjectEx(text) {}
  ~OwnedTextDataObject() override { s_ownClipboardData = false; }
};
} // namespace

const char *KDEClipboardSecretMarkerValue = "secret";

class KDEClipboardSecretMarkerObject : public wxDataObjectSimple
{
public:
  KDEClipboardSecretMarkerObject() : wxDataObjectSimple(wxDataFormat(wxT("x-kde-passwordManagerHint"))) {}

  virtual bool GetDataHere(void *buf) const wxOVERRIDE
  {
    memcpy(buf, KDEClipboardSecretMarkerValue, this->GetDataSize());
    return true;
  }

  virtual size_t GetDataSize() const wxOVERRIDE
  {
    return strlen(KDEClipboardSecretMarkerValue);
  }
};
#endif

Clipboard *Clipboard::self = nullptr;

/**
 * Get pointer to single instance of clipboard manager
 */
Clipboard *Clipboard::GetInstance()
{
  if (self == nullptr) {
    self = new Clipboard();
  }
  return self;
}

/**
 * Destroy the instance
*/
void Clipboard::DeleteInstance()
{
  delete self;
  self = nullptr;
}

/**
 * Call at exit, before wxWidgets destroys wxTheClipboard.
 *
 * wxGTK's "selection_clear_event" handler returns TRUE, so GTK's own
 * handler never runs when another application takes the clipboard, and
 * GTK keeps listing wx's clipboard widget as the owner. Destroying that
 * widget then "releases" the selection: on X11, including XWayland, that
 * sets the selection owner to None, which empties the clipboard another
 * application now owns.
 *
 * For each top-level widget that GTK may list as owning a selection it
 * no longer owns, run GTK's default "selection_clear_event" handler,
 * which only drops GTK's record. A selection we still own is left for
 * GTK to release as usual.
 */
void Clipboard::ForgetLostOwnership()
{
#if defined(__WXGTK__)
  GdkDisplay *display = gdk_display_get_default();
  if (display == nullptr)
    return;

  GList *toplevels = gtk_window_list_toplevels();
  for (GdkAtom selection : {GDK_SELECTION_CLIPBOARD, GDK_SELECTION_PRIMARY}) {
    // On X11 this can be GDK's wrapper for another client's window
    GdkWindow *owner = gdk_selection_owner_get_for_display(display, selection);

    GdkEventSelection event = {};
    event.type = GDK_SELECTION_CLEAR;
    event.selection = selection;
    event.time = GDK_CURRENT_TIME;
    for (GList *l = toplevels; l != nullptr; l = l->next) {
      GtkWidget *widget = GTK_WIDGET(l->data);
      if (owner != nullptr && gtk_widget_get_window(widget) == owner)
        continue; // still owns it
      GtkWidgetClass *widgetClass = GTK_WIDGET_GET_CLASS(widget);
      if (widgetClass->selection_clear_event != nullptr)
        widgetClass->selection_clear_event(widget, &event);
    }
  }
  g_list_free(toplevels);
#endif
}

Clipboard::Clipboard(): m_set(false)
{
  memset(m_digest, 0, sizeof(m_digest));
}

/**
 * Put text data to clipboard
 * @param[in] data data to store in clipboard
 * @param isSensitive if data sensitive, we remember its hash and will clear on ClearCBData() call
 * @return \c true, if we could open the clipboard and put the data
*/
bool Clipboard::SetData(const StringX &data)
{
  wxMutexLocker clip(m_clipboardMutex);

  bool res = false;
  if (wxTheClipboard->Open()) {
#if defined(__UNIX__) && !defined(__WXOSX__)
    // Copying composite object is currently not working as expected on Wayland
    if (wxUtilities::WhatWindowSystem() == wxUtilities::X11) {
      wxDataObjectComposite *dataObjectComposite = new wxDataObjectComposite();
      dataObjectComposite->Add(new OwnedTextDataObject(data.c_str()), true);
      dataObjectComposite->Add(new KDEClipboardSecretMarkerObject(), false);
      res = wxTheClipboard->SetData(dataObjectComposite);
    } else {
      res = wxTheClipboard->SetData(new OwnedTextDataObject(data.c_str()));
    }
#if defined(__WXGTK__)
    // Set after SetData(): wx deletes our previous data object first.
    if (res)
      s_ownClipboardData = true;
#endif
#else
    res = wxTheClipboard->SetData(new wxTextDataObjectEx(data.c_str()));
#endif
    wxTheClipboard->Close();
  }
  m_set = true;
  if (res) {
    // identify data in clipboard as ours, so as not to clear the wrong data later
    // of course, we don't want an extra copy of a password floating around
    // in memory, so we'll use the hash
    SHA256 ctx;
    const wchar_t *str = data.c_str();
    ctx.Update(reinterpret_cast<const unsigned char *>(str), data.length()*sizeof(wchar_t));
    ctx.Final(m_digest);
  }
  return res;
}

bool Clipboard::HasData(const StringX &data) const
{
  if (wxTheClipboard->Open()) {
    wxString clipboardText;
    // Our data is of type text
    if (
      wxTheClipboard->IsSupported(wxDF_TEXT) ||
      wxTheClipboard->IsSupported(wxDF_UNICODETEXT)) 
    {
      wxTextDataObject textData;
      wxTheClipboard->GetData(textData);
      clipboardText = textData.GetText();
    }
    wxTheClipboard->Close();
    return towxstring(data) == clipboardText;
  }
  return false;
}

/**
 * Clear from clipboard data, that we put there previously
 * @return \c true, if we cleared our data, or stored data don't belong to us
*/
bool Clipboard::ClearCBData()
{
  wxMutexLocker clip(m_clipboardMutex);

#if defined(__WXGTK__)
  // s_ownClipboardData tells us, without a round trip, whether we still own
  // the clipboard. Only call Clear() if we do: on Wayland
  // wxClipboard::Clear() empties the clipboard whoever owns it, because
  // gtk_selection_clear_targets() announces a new, empty data source.
  if (m_set) {
    if (!s_ownClipboardData) {
      // Another application has taken the clipboard; nothing of ours to clear.
      memset(m_digest, 0, SHA256::HASHLEN);
      m_set = false;
      pws_os::Trace0(L"Clipboard no longer ours. Nothing to clear.\n");
    }
    else if (wxTheClipboard->Open()) {
      wxTheClipboard->Clear();
      wxTheClipboard->Close();
      memset(m_digest, 0, SHA256::HASHLEN);
      m_set = false;
      pws_os::Trace0(L"Cleared our data from clipboard.\n");
    }
  }
#else
  if (m_set && wxTheClipboard->Open()) {
    wxTextDataObject obj;
    if (wxTheClipboard->IsSupported(wxDF_UNICODETEXT) && wxTheClipboard->GetData(obj)) {
      StringX buf(obj.GetText().data(), obj.GetText().size());
      if (buf.length()) {
        // check if the data on the clipboard is the same we put there
        unsigned char digest[SHA256::HASHLEN];
        SHA256 ctx;

        ctx.Update(reinterpret_cast<const unsigned char *>(buf.c_str()), buf.length()*sizeof(wchar_t));
        ctx.Final(digest);
        if (memcmp(digest, m_digest, SHA256::HASHLEN) == 0) {
          // clear & reset
          wxTheClipboard->Clear();
          memset(m_digest, 0, SHA256::HASHLEN);
          m_set = false;
          // Also trash data in buffer and clipboard somehow?
          pws_os::Trace0(L"Cleared our data from buffer.\n");
        }
        else{
          pws_os::Trace0(L"Buffer doesn't contain our data. Nothing to clear.\n");
        }
      }
    }
    wxTheClipboard->Close();
  }
#endif
  return !m_set;
}

#if defined(__X__) || defined(__WXGTK__)
/**
 * Set current clipboard buffer
 * @param primary if set to \c true, will use PRIMARY selection, otherwise CLIPBOARD X11
 * @param clearOnChange if set to \c true, our previous data will be cleared from previous buffer
 */
void Clipboard::UsePrimarySelection(bool primary, bool clearOnChange) {
  if (primary != wxTheClipboard->IsUsingPrimarySelection()) {
    if (clearOnChange)
      ClearCBData();
    wxTheClipboard->UsePrimarySelection(primary);
  }
}
#endif
