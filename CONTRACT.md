# Hợp đồng tích hợp V2.5

## HTTP cục bộ

Tiền tố `/api/v1`, JSON UTF-8. GET health, config, sample, history, drafts và traffic/{z}/{x}/{y}.png. POST manual, manual-bookmarks, manual-lookup, bookmark, place-info, google-search, places, suggest, parse, plan, chat, draft, save. Xem điều phối trong gateway/app.py. H1 dùng manual. manual-lookup tra địa chỉ, manual-bookmarks đọc các mục đánh dấu. Các API cần dịch vụ thật có thể không khả dụng. H2 tắt thì không gọi plan/chat/parse/draft/save hoặc import từ Web.

POST manual gửi một lệnh mỗi lần. Đọc `{"op":"session.state"}` khi mở trang. Gửi lại version vừa nhận với thao tác tiếp theo. Gateway khóa toàn bộ giao dịch hỏi đáp và nạp chặng. STALE yêu cầu đồng bộ trước khi sửa. LOST báo tiến trình mất kết nối. Phiên phục vụ một người và một lịch đang mở. version kiểm soát phiên, revision kiểm soát bản ghi trên đĩa.

## JSONL C++

`manual_cli <thư-mục-dữ-liệu>` đọc một đối tượng mỗi dòng, trả một dòng. Ví dụ chạy được trong tests/manual/demo.jsonl. health, catalog.import/load/session/demo và legs.load là lệnh trực tiếp cho Core. Các lệnh dùng trên Web như sau.

| Lệnh | Dữ liệu và kết quả |
|---|---|
| session.state | active, dirty, draft_id, revision, draft, report, can_undo, can_redo, source_route_id và origin nếu có |
| draft.create | trip, stops, demo tùy chọn trên Web. Cấp mã một lần ở revision 0 |
| draft.import | Web gửi session_id và plan_id. Gateway tra phương án rồi chuyển trip, places, stops, legs, source_route_id, origin và candidates tùy chọn sang Core với xác nhận |
| draft.open/close | open theo draft_id. Xác nhận discard khi bỏ bản chưa lưu. Mở lại xóa lịch sử chỉnh sửa và kiểm tra lại |
| draft.list | ids, items gồm tên, ngày, điểm, revision, chi phí đã biết |
| draft.save | confirmed=true, revision, Web gửi cả draft_id. SAVED tăng revision. Gửi lại cùng bản có thể trả ALREADY_SAVED. Xung đột trả ID_CONFLICT |
| draft.copy/rename/remove | draft_id, revision, confirmed=true, rename thêm title. Đóng trước khi đổi tên hoặc gỡ lịch đang mở. CLI nhận cả draft.delete |
| place.get/add/update/remove | id hoặc place đầy đủ. remove cần confirmed. Danh mục mẫu chỉ đọc |
| place.range | bounds theo nam, tây, bắc, đông. text, tag, exclude_selected và page từ 1. Mỗi trang 10 điểm |
| place.top | cùng vùng và lọc, rank RATING_DESC hoặc PRICE_ASC, k nguyên 1–10, bỏ page |
| alternatives | index, tag, bounds. mode TOP thêm rank/k hoặc PAGE dùng page. order theo giá, rating hoặc TRAVEL_ASC. options gồm place và preview |
| edit | action ADD/REPLACE có stop, REMOVE có index, MOVE thêm to, SET_VISIT dùng visit_minutes, SET_PRICE dùng estimate, SET_TRIP dùng trip. Chỉ số từ 0 |
| undo/redo/check | hai lệnh đầu trả changed và trạng thái. check trả báo cáo hiện hành |
| legs.missing/upsert/clear | pairs có hướng, hoặc legs gồm from, to, status, minutes nếu OK. manual=true cho phút tự nhập. clear xóa dữ liệu chặng |

Trip dùng title, date YYYY-MM-DD, start_label, start_lat, start_lng, transport, departure, deadline, max_wait_minutes, party_size, budget. Phút nguyên tính từ 0h, hạn cuối tối đa 1440. Tiền nguyên int64 VND cho cả nhóm, giá điểm theo người. null là chưa rõ. Miễn phí phải có giá xác minh bằng 0. Không tự gán 0 cho giá thiếu. Stop có id, visit_minutes, estimate và meal. Báo cáo gồm rows, known_cost, unknown_count, finish, issues và verdict OK/WARNING/INCOMPLETE/CONFLICT. Lỗi trả status ERROR với code như INVALID_INPUT, DATA_ERROR, NOT_FOUND, ID_CONFLICT, SAVE_FAILED, INTERNAL.

## H2 và lưu

Đầu vào mẫu trong tests/fixtures/plan_ok_input.json. Tối đa 15 ứng viên, 1–4 điểm. COST ưu tiên tổng giá rồi điểm và thời gian. RATING/BALANCED ưu tiên điểm rồi thời gian và giá. Tiếp theo so chuỗi ID và nhãn bữa. Chạm giới hạn tìm kiếm trả SEARCH_INTERRUPTED. FALLBACK dùng chứng cứ thiếu điều kiện rồi thử nới từng ràng buộc. Không cam kết chẩn đoán duy nhất nếu nhiều nguyên nhân cùng xảy ra.

Bản lưu là snapshot v1 của ManualStore. origin tùy chọn chứa JSON gốc rút gọn, khung bữa riêng và chặng tự nhập hoặc mô phỏng còn dùng được. H2 giữ snapshot điểm nhập, H1 dùng danh mục theo ngày. Không tự chuyển history.jsonl cũ. API cũ draft trả planned_finish và manual_report. Trường finish khi xem phương án chưa chỉnh ở API cũ theo giờ H2. Web dùng report.finish từ manual. save cũ chỉ ghi thêm nhật ký H2 sau khi lưu thành công. Thư viện luôn đọc ManualStore.
