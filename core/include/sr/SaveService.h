// SmartRoute V2.3 - SaveService.h
// Owner: N5. Chi duoc goi boi lenh "smartroute save" SAU buoc 6 va xac nhan cua nguoi dung.
#pragma once
#include <string>
#include "sr/Repository.h"

namespace sr {

class SaveService {
public:
    explicit SaveService(IRouteRepository& repo) : repo_(repo) {}  // muon repo
    // routeId sai dinh dang -> InvalidInput. payload rong -> InvalidInput.
    // savedAt do SaveService dien (gio UTC hien tai, "YYYY-MM-DDTHH:MM:SSZ").
    // C++ KHONG tinh lai SHA-256: Gateway la nguon duy nhat tao route_id.
    SaveStatus save(const std::string& routeId, const std::string& canonicalPayload);

private:
    IRouteRepository& repo_;
};

}  // namespace sr
