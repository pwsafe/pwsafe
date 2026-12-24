/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/

/** \file StatusBar.h
 * Wrapper for wxStatusBar, same name/functionality as MFC version
 */

#ifndef _STATUSBAR_H_
#define _STATUSBAR_H_

#include <wx/statusbr.h>
#include <wx/timer.h>

/*
SB_FLASH_TIME       The length of time, in milliseconds, that the clipboard
                    action field is left blank before its new text is shown,
                    as a visual cue that something was copied.
*/
#define SB_FLASH_TIME 300

class StatusBar : public wxStatusBar
{
 public:
  enum class Field { 
    DOUBLECLICK = 0, CLIPBOARDACTION,
    MODIFIED, READONLY, NUM_ENT, FILTER,
    COUNT
  };

  StatusBar(wxWindow *parent, wxWindowID id = wxID_ANY, long style = wxSTB_DEFAULT_STYLE)
    : wxStatusBar(parent, id, style), m_flashTimer(this)
    {
      Bind(wxEVT_TIMER, &StatusBar::OnFlashTimer, this, m_flashTimer.GetId());
    }

  virtual ~StatusBar() {}

  void Setup()
  {
    const int FIELDS = static_cast<std::underlying_type<Field>::type>(Field::COUNT);
    const int widths[FIELDS] = { -6, -3, -1, -1, -2, -1 };
    SetFieldsCount(FIELDS, widths);
    SetFont(GetFont().MakeSmaller());
  }

  void SetStatusText(const wxString &text, Field field)
  {
    wxStatusBar::SetStatusText(text, static_cast<std::underlying_type<Field>::type>(field));
  }

  // Set the text of the clipboard action field. If the text differs from
  // what was last set, the field is left blank briefly before the new text
  // is shown, as a visual cue that something was copied.
  // Use this instead of SetStatusText for this field.
  void SetClipboardActionText(const wxString &text)
  {
    if (text != m_clipboardActionText) {
      m_clipboardActionText = text;
      m_flashTimer.Stop();

      // Blank the field, and let the timer show the new text. Don't bother
      // if the new text is itself blank - there's nothing to draw attention to.
      if (!wxString(text).Trim().IsEmpty() &&
          m_flashTimer.Start(SB_FLASH_TIME, wxTIMER_ONE_SHOT)) {
        SetStatusText(wxEmptyString, Field::CLIPBOARDACTION);
      }
    }

    // Show the text now, unless we're waiting for the timer to do so
    if (!m_flashTimer.IsRunning())
      SetStatusText(m_clipboardActionText, Field::CLIPBOARDACTION);
  }

  void OnColourChange(wxSysColourChangedEvent& event)
  {
#ifdef __WXOSX__
    SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
    SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_INACTIVECAPTIONTEXT));
#endif
    event.Skip();
  }

 private:
  void OnFlashTimer(wxTimerEvent& WXUNUSED(event))
  {
    SetStatusText(m_clipboardActionText, Field::CLIPBOARDACTION);
  }

  // Running while the clipboard action field is blanked, waiting to show the text
  wxTimer m_flashTimer;
  wxString m_clipboardActionText;
};

#endif /* _STATUSBAR_H_ */
