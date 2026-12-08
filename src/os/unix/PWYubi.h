/*
* Copyright (c) 2003-2026 Rony Shapiro <ronys@pwsafe.org>.
* All rights reserved. Use of the code is allowed under the
* Artistic License 2.0 terms, as specified in the LICENSE file
* distributed with this code, or available from
* http://www.opensource.org/licenses/artistic-license-2.0.php
*/

#ifndef __PWYUBI_H
#define __PWYUBI_H

#include <pthread.h> // for pthread_mutex_*
#include <atomic>
#include <string>

class PWYubi {
public:
  PWYubi();
  ~PWYubi();
  bool IsYubiInserted() const;
  bool GetSerial(unsigned int &serial) const;
  bool WriteSK(const unsigned char *sk, size_t sklen);

  // This will return true iff user inserts a YubiKey in the lifetime
  // of the process.
  // We use it to show the YubiKey controls in the UI.
  static bool YubiExists() {return s_yubiDetected;}

  // request is non-blocking
  // GetResponse returns pending until done or timeout. If ERROR returned,
  // call GetErrStr for details.
  bool RequestHMacSHA1(const unsigned char *challenge, unsigned int len);
  // If RequestHMacSHA1 failed, was it because the YubiKey's busy, that is,
  // still waiting to be touched for a previous request (ours or another
  // application's)?
  bool IsBusy() const {return m_busy;}
  enum RequestStatus {DONE, PENDING, TIMEOUT, ERROR};
  enum {RESPLEN=20, SHA1_MAX_BLOCK_SIZE=64};

  // GetResponse blocks while the YubiKey's waiting to be touched. To give
  // up on it, set *cancel (if given) to true and then call AbortRequest(),
  // in that order, from another thread. GetResponse will then return shortly.
  RequestStatus GetResponse(unsigned char resp[RESPLEN],
                            const std::atomic<bool> *cancel = nullptr);

  // Tells the YubiKey to stop waiting for a touch, if a GetResponse is in
  // progress in another thread. Doesn't block for long, even though GetResponse does.
  // Best effort: not all YubiKeys comply, see the implementation for details.
  static void AbortRequest();

  // if GetErrStr().empty(), then no error:
  const std::wstring &GetErrStr() const {return m_ykerrstr;}
private:
  void report_error() const;
  mutable bool m_isInited;
  static std::atomic<bool> s_yubiDetected;
  static pthread_mutex_t s_mutex;
  mutable std::wstring m_ykerrstr;
  RequestStatus m_reqstat;
  bool m_busy;
};
#endif /* __PWYUBI_H */
//-----------------------------------------------------------------------------
// Local variables:
// mode: c++
// End:
