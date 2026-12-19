# Sơ đồ tích hợp

## Kiến trúc
```mermaid
flowchart LR
 Web --> HTTP[Gateway Python cục bộ]
 HTTP -->|JSONL qua pipe| Session[manual_cli / sr_core]
 HTTP -->|khi bật H2| Planner[smartroute / sr_auto]
 HTTP -->|dữ liệu chặng| Cache[Cache và Maps]
 Session --> Cat[CatalogStore]
 Session --> Store[ManualStore]
 Planner -->|Route| HTTP
```

## Lớp và quyền sở hữu
```mermaid
classDiagram
 Session *-- ItineraryEditor
 ItineraryEditor *-- Draft
 ItineraryEditor *-- "2" Stack
 Stack *-- DynamicArray
 Session *-- IndexedCatalog
 IndexedCatalog *-- HashMap
 IndexedCatalog *-- SortedPlaceIndex
 IndexedCatalog *-- DynamicArray
 Session *-- ManualStore
 Session *-- ScheduleValidator
 Session *-- ReplacementFinder
 Session *-- LoadedLegs
 IPlaces <|.. SessionPlaces
 IPlaces <|.. IndexedCatalog
 ILegs <|.. LoadedLegs
 ScheduleValidator ..> IPlaces
 ScheduleValidator ..> ILegs
 ReplacementFinder ..> BoundedHeap
 ReplacementFinder ..> ScheduleValidator
```

## Trình tự chỉnh lịch
```mermaid
sequenceDiagram
 actor U as Người dùng
 participant W as Web
 participant G as Gateway
 participant C as Session
 U->>W: Đổi thời lượng
 W->>G: edit kèm version
 G->>C: SET_VISIT
 C->>C: Kiểm tra trên bản sao trước khi commit
 C-->>G: Draft và report
 G->>C: legs.missing
 opt Có dữ liệu bổ sung
 G->>C: legs.upsert
 end
 G->>C: session.state
 C-->>G: Draft, report, cờ Undo và Redo
 G-->>W: Trạng thái và version
 W-->>U: Cập nhật danh sách và bản đồ
```

## Hai hướng
```mermaid
flowchart TD
 A[Trang chủ] --> B[Tự tạo]
 A --> C[Gợi ý]
 A --> L[Thư viện]
 B --> D[Nhập Trip và chọn điểm]
 C --> E[Planner]
 E -->|OK| F[Chọn phương án]
 E -->|FALLBACK| C
 F --> G[draft.import]
 D --> H[Trình chỉnh lịch]
 G --> H
 L -->|draft.open| H
 H --> I[Kiểm tra và lưu]
```

## Thay thế
```mermaid
flowchart LR
 B[Chọn vị trí] --> Q[Vùng và loại]
 Q --> K[Top K bỏ điểm đã chọn]
 K --> T[Chặng vào và ra nếu có]
 T --> P[Thử trên bản sao]
 P --> C{Xác nhận}
 C -->|Có| R[REPLACE và kiểm tra]
 C -->|Không| U[Giữ lịch]
```

## Hoàn tác
```mermaid
flowchart TD
 E{Edit làm đổi lịch} -->|Có| P[Đẩy bản cũ vào Undo]
 P --> S[Nhận bản mới và xóa Redo]
 E -->|Không hoặc lỗi| N[Giữ cả hai stack]
 U[Undo có dữ liệu] --> V[Đẩy hiện tại vào Redo rồi lấy đỉnh Undo]
 R[Redo có dữ liệu] --> T[Đẩy hiện tại vào Undo rồi lấy đỉnh Redo]
 V --> X[Kiểm tra chặng và báo cáo]
 T --> X
```

## Lưu thống nhất
```mermaid
flowchart TD
 H1[draft.create] --> D[Draft có ID]
 H2[draft.import] --> D
 O[draft.open] --> D
 D --> A{Xác nhận}
 A -->|Có| B[draft.save và FileLock]
 B -->|Bản trùng| X[ALREADY_SAVED]
 B -->|Sai revision| Y[ID_CONFLICT]
 B -->|Hợp lệ| Z[Ghi tạm và thay tệp]
 Z -->|Thành công| M[SAVED]
 M --> L[Thư viện]
 M -. API save cũ .-> J[Nhật ký H2 tùy chọn]
 A -->|Không| D
```
