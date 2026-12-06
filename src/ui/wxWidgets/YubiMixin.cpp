/*
 * Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
 * All rights reserved. Use of the code is allowed under the
 * Artistic License 2.0 terms, as specified in the LICENSE file
 * distributed with this code, or available from
 * http://www.opensource.org/licenses/artistic-license-2.0.php
 */

/** \file YubiMixin.cpp
* 
*/

// For compilers that support precompilation, includes "wx/wx.h".
#include <wx/wxprec.h>

#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/weakref.h>

#include "core/Util.h" // for trashMemory()
#include "os/unix/PWYubi.h"
#include "os/sleep.h"

#include "YubiMixin.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#ifdef YUBI_USE_POLLING_THREAD
#include <stop_token>
#endif
#include <system_error>
#include <thread>
#include <vector>

std::atomic<int> YubiMixin::s_pollingInterval{YubiMixin::POLLING_INTERVAL_DEFAULT};

/*
 * Talking to the YubiKey can block: probing for presence may stall on USB
 * enumeration, and waiting for the user to touch the key blocks until the
 * touch or a timeout of many seconds. None of that may happen on the UI
 * thread, or the application stops responding (GH2001). So:
 *
 * - If std::jthread is supported (YUBI_USE_POLLING_THREAD), presence is probed by a single, process-wide
 *   background thread, which caches the result in s_inserted. It only probes
 *   while at least one YubiMixin is set up. Otherwise, presence is probed in
 *   the UI thread's timer event, as it used to be.
 * - A challenge-response runs in a worker thread of its own, while
 *   PerformChallengeResponse() keeps the UI thread dispatching events.
 *
 * yk_init()/yk_release() aren't reference counted, so the lifetimes of PWYubi
 * objects in different threads mustn't overlap. s_deviceMutex ensures this.
 * Note that it may be held for a long time (by a challenge-response that's
 * waiting for the user), so only the challenge-response's worker thread waits for
 * it. The others try_lock() it, and make do with the cached value if it's busy.
 */
namespace {
  std::mutex s_deviceMutex;         // serializes PWYubi object lifetimes across threads
  std::atomic<bool> s_inserted{false}; // last known presence of a YubiKey
  std::atomic<bool> s_probed{false};   // is s_inserted valid?

  // Probe for a YubiKey, unless the device is busy in another thread.
  // Returns false if busy, in which case inserted is untouched.
  bool TryProbe(bool &inserted)
  {
    std::unique_lock<std::mutex> deviceLock(s_deviceMutex, std::try_to_lock);
    if (!deviceLock.owns_lock())
      return false;
    const PWYubi yubi;
    inserted = yubi.IsYubiInserted();
    s_inserted.store(inserted);
    s_probed.store(true);
    return true;
  }

#ifdef YUBI_USE_POLLING_THREAD
  std::atomic<int> s_pollUsers{0};      // number of YubiMixins currently set up
  std::mutex s_pollMutex;               // protects s_pollNow
  bool s_pollNow = false;               // set to make the polling thread probe without delay
  std::condition_variable_any s_pollCV; // signals a change of s_pollNow

  void PollerMain(std::stop_token stopToken)
  {
    while (!stopToken.stop_requested()) {
      if (s_pollUsers.load() > 0 && YubiMixin::IsPollingEnabled()) {
        bool inserted = false;
        TryProbe(inserted);
      }
      const int interval = std::max(YubiMixin::GetPollingInterval(),
                                    static_cast<int>(YubiMixin::POLLING_INTERVAL_MIN));
      std::unique_lock<std::mutex> lock(s_pollMutex);
      // Sleeps for interval, unless told to probe now or asked to stop:
      s_pollCV.wait_for(lock, stopToken, std::chrono::milliseconds(interval), [] { return s_pollNow; });
      s_pollNow = false;
    }
  }

  void StartPoller()
  {
    // Started on first use, stopped and joined upon exit. As a local static,
    // it's destroyed before the namespace-scope objects above that it uses.
    static std::jthread poller(PollerMain);
  }
#endif // YUBI_USE_POLLING_THREAD

  // State of a challenge-response request. Shared between the UI thread and
  // the worker thread, so that it outlives whichever finishes first.
  struct ChallengeResponseJob {
    unsigned char challenge[PWYubi::SHA1_MAX_BLOCK_SIZE] = {};
    unsigned int challengeLen = 0;
    unsigned char hmac[PWYubi::RESPLEN] = {};
    bool requested = false;
    bool busy = false; // request refused as the YubiKey's waiting on a previous one
    PWYubi::RequestStatus status = PWYubi::ERROR;
    std::atomic<bool> done{false}; // set last by the worker; the rest is the UI's to read after that
    std::atomic<bool> cancelled{false}; // set by the UI if the user gave up

    ~ChallengeResponseJob()
    {
      trashMemory(challenge, sizeof(challenge));
      trashMemory(hmac, sizeof(hmac));
    }
  };

  void ChallengeResponseMain(std::shared_ptr<ChallengeResponseJob> job)
  {
    {
      std::lock_guard<std::mutex> deviceLock(s_deviceMutex);
      PWYubi yubi;
      job->requested = yubi.RequestHMacSHA1(job->challenge, job->challengeLen);
      job->busy = !job->requested && yubi.IsBusy();
      if (job->requested) {
        do {
          job->status = yubi.GetResponse(job->hmac, &job->cancelled); // blocks until touched, timeout or abort
          if (job->status == PWYubi::PENDING && !job->cancelled.load())
            pws_os::sleep_ms(250);
        } while (job->status == PWYubi::PENDING && !job->cancelled.load());
      }
    }
    job->done.store(true);
  }

  // Disables all the controls of a top-level window, except for those that
  // are needed to cancel it, for as long as the object lives.
  class InputBlocker {
  public:
    InputBlocker(wxWindow *top, const wxWindow *keep1, const wxWindow *keep2)
      : m_focus(wxWindow::FindFocus())
    {
      if (top != nullptr)
        Block(top, keep1, keep2);
    }

    ~InputBlocker()
    {
      for (auto &win : m_disabled) {
        if (win)
          win->Enable();
      }
      if (m_focus && m_focus->IsEnabled())
        m_focus->SetFocus();
    }

  private:
    void Block(wxWindow *parent, const wxWindow *keep1, const wxWindow *keep2)
    {
      for (auto *child : parent->GetChildren()) {
        if (child == keep1 || child == keep2 || child->IsTopLevel())
          continue;
        if (!child->GetChildren().empty()) {
          Block(child, keep1, keep2); // a container: disable what's in it instead
        } else if (child->IsThisEnabled()) {
          child->Disable();
          m_disabled.emplace_back(child);
        }
      }
    }

    std::vector<wxWeakRef<wxWindow>> m_disabled;
    wxWeakRef<wxWindow> m_focus;
  };
}

YubiMixin::~YubiMixin()
{
  delete m_pollingTimer;
#ifdef YUBI_USE_POLLING_THREAD
  if (m_pollUser)
    --s_pollUsers;
#endif
}

void YubiMixin::SetupMixin(wxEvtHandler *eventHandler, wxWindow *btn, wxWindow *status, int timerId)
{
  m_prompt1 = _("Activate YubiKey"); // change via SetPrompt1
  m_prompt2 = _("Touch YubiKey's button"); // change via SetPrompt2
  m_btn = btn;
  m_status = status;

#ifdef YUBI_USE_POLLING_THREAD
  // Probe here only if there's no cached value to use: the first time
  // (the cost is the same as it always was), or if polling's disabled.
  bool inserted = s_inserted.load();
  if (!s_probed.load() || !IsPollingEnabled())
    TryProbe(inserted);
  m_present = !inserted; // lie to trigger correct actions in timer event

  if (!m_pollUser) {
    m_pollUser = true;
    ++s_pollUsers;
  }
  StartPoller();
  { // refresh the cached value now
    std::lock_guard<std::mutex> lock(s_pollMutex);
    s_pollNow = true;
  }
  s_pollCV.notify_all();
#else
  m_present = !IsYubiInserted(); // lie to trigger correct actions in timer event
#endif

  if (m_btn != nullptr && m_status != nullptr) {
    // Hide Yubi controls if user doesn't have one:
    m_btn->Show(yubiExists());
    m_status->Show(yubiExists());
    if (IsPollingEnabled() && timerId != YubiMixin::POLLING_TIMER_NONE) {
      if (m_pollingTimer == nullptr) {
        m_pollingTimer = new wxTimer(eventHandler, timerId);
      }
      m_pollingTimer->Start(GetPollingInterval());
    }
  }
}

bool YubiMixin::yubiExists() const
{
  return PWYubi::YubiExists();
}

void YubiMixin::yubiInserted(void)
{
  m_btn->Enable(true);
  m_status->SetForegroundColour(wxNullColour);
  m_status->SetLabel(m_prompt1);
}

void YubiMixin::yubiRemoved(void)
{
  m_btn->Enable(false);
  m_status->SetForegroundColour(wxNullColour);
  m_status->SetLabel(_("Insert YubiKey"));
}

bool YubiMixin::IsYubiInserted() const
{
  // Never blocks on a busy device: falls back to the last known state.
  bool inserted = s_inserted.load();
  TryProbe(inserted);
  return inserted;
}

void YubiMixin::HandlePollingTimer()
{
  // Timer events are still dispatched while waiting for the YubiKey's
  // response. Leave the controls and the prompt alone until that's over.
  if (m_inRequest)
    return;

  // Show Yubi controls when inserted first time:
  if (yubiExists() && (!m_btn->IsShown() || !m_status->IsShown())) {
    m_btn->Show(true);
    m_status->Show(true);
    updateLayout();
  }

#ifdef YUBI_USE_POLLING_THREAD
  bool inserted = s_inserted.load(); // Use a background polling thread to avoid blocking the main thread
#else
  bool inserted = IsYubiInserted();
#endif
  if (inserted != m_present) {
    m_present = inserted;
    UpdateStatus();
  }
}

void YubiMixin::SetPollingInterval(int value) {
  if (value <= YubiMixin::POLLING_INTERVAL_OFF) {
    s_pollingInterval = YubiMixin::POLLING_INTERVAL_OFF; // indicates to disable the polling
  }
  else if (value < YubiMixin::POLLING_INTERVAL_MIN /* ms */) {
    s_pollingInterval = YubiMixin::POLLING_INTERVAL_MIN; // limit the polling interval to a minimum
  }
  else if (value > YubiMixin::POLLING_INTERVAL_MAX /* ms */) {
    s_pollingInterval = YubiMixin::POLLING_INTERVAL_MAX; // limit the polling interval to a maximum
  }
  else {
    s_pollingInterval = value;  // the user defined polling interval
  }
}

void YubiMixin::UpdateStatus()
{
  if (m_present)
    yubiInserted();
  else
    yubiRemoved();

  updateLayout();
}

void YubiMixin::updateLayout()
{
  // Update the dialog's layout as additional controls
  // have appeared or the prompt has changed.
  if (m_btn) {
    auto *parent = m_btn->GetParent();
    if (parent != nullptr) {
      parent->GetSizer()->Layout();
    }
  }
}

bool YubiMixin::PerformChallengeResponse(wxWindow *win,
            const StringX &challenge,
            StringX &response,
            bool oldYubiChallenge)
{
  bool retval = false;
  if (m_inRequest) // can't happen, as the button's disabled while waiting
    return false;
  m_status->SetForegroundColour(wxNullColour);
  m_status->SetLabel(m_prompt2);
  ::wxSafeYield(win); // get text to update
  BYTE chalBuf[PWYubi::SHA1_MAX_BLOCK_SIZE];
  memset(chalBuf, 0, PWYubi::SHA1_MAX_BLOCK_SIZE);
  BYTE chalLength;

  /*
   * Following mess is to fix BR1201:
   * Root cause: sizeof(TCHAR) on Windows is 2, but 4 on Linux
   * This caused a challenge of L"abc" to be {a\0b\0c\0} on Windows,
   * but {a\0\0\0b\0\0\0c\0\0\0} on Linux.
   *
   * Starting with this fix (0.94, 16 July 2014), Linux
   * will generate the same challenge as Windows UNLESS
   * oldYubiChallenge is true.
   * This will allow users to read pre-0.94 databases
   * but save them in a manner that will be compatible
   * with Windows.
   */
  if (oldYubiChallenge) {
    chalLength = BYTE(challenge.length() * sizeof(TCHAR));
    if (chalLength > PWYubi::SHA1_MAX_BLOCK_SIZE)
      chalLength = PWYubi::SHA1_MAX_BLOCK_SIZE;
  
    memcpy(chalBuf, challenge.c_str(), chalLength);
  } else { // emulate Windows challenge
    chalLength = BYTE(challenge.length() * 2);
    if (chalLength > PWYubi::SHA1_MAX_BLOCK_SIZE)
      chalLength = PWYubi::SHA1_MAX_BLOCK_SIZE;
    const BYTE *b = reinterpret_cast<const BYTE *>(challenge.c_str());
    for (BYTE i = 0; i < chalLength; i+=2, b+=sizeof(TCHAR)) {
      chalBuf[i] = *b; chalBuf[i+1] = *(b+1);
    }
  }

  // The request blocks until the user touches the YubiKey or it times out,
  // so it's done in a worker thread while we keep dispatching events here.
  auto job = std::make_shared<ChallengeResponseJob>();
  memcpy(job->challenge, chalBuf, chalLength);
  job->challengeLen = chalLength;
  trashMemory(chalBuf, sizeof(chalBuf));

  try {
    // A detached std::thread rather than a std::jthread, as we mustn't
    // have to wait for it if the user cancels.
    std::thread(ChallengeResponseMain, job).detach();
  } catch (const std::system_error &) {
    m_status->SetForegroundColour(*wxRED);
    m_status->SetLabel(_("Error: Bad response from YubiKey"));
    return false;
  }

  wxWindow *top = wxGetTopLevelParent(win);
  auto *dlg = wxDynamicCast(top, wxDialog);
  const bool wasModal = dlg != nullptr && dlg->IsModal();
  bool cancelled = false;
  m_inRequest = true;
  {
    // Events are dispatched while we wait, so the user can cancel. Everything
    // else is disabled, so that they can't do anything else (such as this, again).
    InputBlocker blocker(top, top != nullptr ? top->FindWindow(wxID_CANCEL) : nullptr, m_status);
    while (!job->done.load()) {
      wxTheApp->Yield(true);
      if ((wasModal && !dlg->IsModal()) || (top != nullptr && !top->IsShown())) {
        // Dialog was cancelled. Tell the YubiKey to stop waiting for a touch,
        // so that it's available again without waiting for it to time out.
        // We don't wait for the worker, it'll finish by itself shortly.
        job->cancelled.store(true); // before AbortRequest(), see PWYubi.h
        PWYubi::AbortRequest();
        cancelled = true;
        break;
      }
      wxMilliSleep(20);
    }
  }
  m_inRequest = false;

  if (cancelled)
    return false;

  if (job->requested) {
    if (job->status == PWYubi::DONE) {
      // The returned hash is the passkey
      response = Bin2Hex(job->hmac, PWYubi::RESPLEN);
      retval = true;
    } else {
      if (job->status == PWYubi::TIMEOUT) {
        m_status->SetForegroundColour(*wxRED);
        m_status->SetLabel(_("Timeout - please try again"));
      } else { // error
        m_status->SetForegroundColour(*wxRED);
        m_status->SetLabel(_("Error: Bad response from YubiKey"));
      }
    }
  } else if (job->busy) {
    // May happen after cancelling a request, with a YubiKey that can't be told to abort.
    m_status->SetForegroundColour(*wxRED);
    m_status->SetLabel(_("YubiKey busy - try again when flashing stops"));
  } else {
    m_status->SetForegroundColour(*wxRED);
    m_status->SetLabel(_("Error: Unconfigured YubiKey?"));
  }
  return retval;
}

StringX YubiMixin::Bin2Hex(const unsigned char *buf, int len) const
{
  std::wostringstream os;
  os << std::setw(2);
  os << std::setfill(L'0');
  for (int i = 0; i < len; i++) {
    os << std::hex << std::setw(2) << int(buf[i]);
  }
  return StringX(os.str().c_str());
}
