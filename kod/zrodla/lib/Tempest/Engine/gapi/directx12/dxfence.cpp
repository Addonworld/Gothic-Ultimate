#if defined(TEMPEST_BUILD_DIRECTX12)

#include "dxfence.h"

#include "dxdevice.h"

using namespace Tempest;
using namespace Tempest::Detail;

void DxFence::wait() {
  dxAssert(device->waitFence(*this, std::numeric_limits<uint64_t>::max()));
  }

bool DxFence::wait(uint64_t timeout) {
  HRESULT res = device->waitFence(*this, timeout);
  if(res==WAIT_TIMEOUT)
    return false;
  clearPayload();
  dxAssert(res);
  return true;
  }

void DxFence::setPayload(std::vector<ResPtr>&& res) {
  std::lock_guard<SpinLock> guard(syncRes);
  std::swap(holdRes, res); // old payload, if any, is released by caller
  }

void DxFence::clearPayload() {
  std::vector<ResPtr> res;
  {
  std::lock_guard<SpinLock> guard(syncRes);
  std::swap(holdRes, res);
  }
  // resources are released here, out of lock
  }

#endif

