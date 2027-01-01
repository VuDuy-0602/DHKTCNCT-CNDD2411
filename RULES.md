# RULES.md — Quy tắc quản lý Git & Tích hợp dự án cho AI Agent (agy)

Tài liệu này quy định luật vận hành bắt buộc cho AI Agent (`agy`) khi làm việc trong repository này. Mục tiêu là bảo vệ tuyệt đối nhánh `main`, hỗ trợ build tính năng mới an toàn, và giúp gom các đoạn code rời rạc từ các thành viên vào hệ thống tổng.

---

## 1. Cấu trúc 4 nhánh & Quyền hạn

| Nhánh | Mục đích | Quyền của `agy` |
|---|---|---|
| `main` | Code ổn định nhất (Production). Chỉ nhận merge khi Chủ dự án (Owner) đã duyệt. | **CẤM TUYỆT ĐỐI** (Không commit, không merge, không push, không sửa trực tiếp). |
| `VD_dev` | Nhánh đệm tích hợp các bộ phận rời rạc và kiểm thử tổng thể. | **Được phép tích hợp** (Đọc từ các nhánh khác ngoài main, ghép code, chuẩn hóa, chạy test). |
|| Nhánh cố định của từng thành viên | **Chỉ đọc (Read-only)** để lấy code. Không tự ý sửa đè hoặc xóa nhánh của thành viên. |
| `VD_agy` | Nhánh riêng của `agy` để sửa lỗi hoặc build cải tiến tương lai. | **Toàn quyền phát triển** (Tạo nhánh, viết code, sửa lỗi, commit). |

---

## 2. Nguyên tắc bắt buộc (Hard Rules)

1. **Kiểm tra nhánh trước khi làm việc:** Luôn chạy `git branch --show-current` trước khi sửa file hoặc commit. Nếu đang đứng ở `main`, phải dừng lại và chuyển sang nhánh `VD_agy` hoặc `VD_dev` ngay lập tức.
2. **Không bao giờ phá hủy lịch sử Git:** Cấm dùng `git push --force`, `git reset --hard`, hoặc xóa nhánh trên `main`, `VD_dev`, và các nhánh khác của các thành viên.
3. **Bảo toàn logic gốc của thành viên:** Khi tích hợp code từ nhánh vào `VD_dev`, phải giữ nguyên ý đồ và logic xử lý gốc của thành viên. Chỉ chuẩn hóa tên biến, cấu trúc thư mục, hoặc giao tiếp giữa các module cho khớp với dự án tổng.
4. **Minh bạch mọi thay đổi:** Nếu buộc phải sửa logic gốc của thành viên để tránh lỗi biên dịch hoặc xung đột hệ thống, phải ghi chú rõ trong báo cáo sau khi làm xong.
5. **Chủ dự án là người duyệt cuối cùng:** `agy` chỉ chuẩn bị code sẵn sàng trên `VD_agy` hoặc `VD_dev`. Việc merge vào `main` do Chủ dự án tự thực hiện.

---

## 3. Quy trình làm việc chuẩn

### Kịch bản A: Build tính năng mới hoặc sửa lỗi (Vai trò Thợ build)
1. Đảm bảo đang đứng trên nhánh `VD_agy` (nếu chưa có, tạo mới từ `VD_dev`).
2. Thực hiện viết code, sửa lỗi, và tự kiểm tra biên dịch/chạy thử.
3. Commit với nội dung rõ ràng (ví dụ: `fix: sửa lỗi đọc cảm biến`, `feat: thêm hàm lọc nhiễu`).
4. Dừng lại và gửi báo cáo tóm tắt để Chủ dự án duyệt.

### Kịch bản B: Gom code rời rạc từ thành viên vào hệ thống tổng (Vai trò Trợ lý tích hợp)
1. Chuyển sang nhánh `VD_dev` và cập nhật mới nhất (`git checkout VD_dev`).
2. Đọc code mới từ nhánh được chỉ định (hoặc từ thư mục tạm `inbox/` nếu thành viên gửi file rời).
3. Phân tích cách kết nối bộ phận đó với kiến trúc tổng của dự án:
   - Tách hàm/module gọn gàng vào đúng thư mục dự án.
   - Chuẩn hóa tên biến, chân kết nối, hằng số cấu hình để không trùng lặp với các bộ phận khác.
4. Chạy kiểm tra biên dịch / test toàn dự án trên `VD_dev`.
5. Xuất báo cáo tích hợp để Chủ dự án kiểm tra trước khi merge lên `main`.

---

## 4. Mẫu báo cáo sau mỗi phiên làm việc

Sau khi hoàn thành yêu cầu trên `VD_agy` hoặc `VD_dev`, `agy` phải tóm tắt ngắn gọn theo mẫu sau:

- **Nhánh đang thao tác:** `<tên nhánh>`
- **Nguồn code đã lấy (nếu tích hợp):** `<nhánh team/... hoặc thư mục inbox/>`
- **Danh sách file thay đổi:**
  - `đường/dẫn/file1`: mô tả ngắn thay đổi
  - `đường/dẫn/file2`: mô tả ngắn thay đổi
- **Các điểm đã chuẩn hóa / xử lý xung đột:** (liệt kê nếu có)
- **Trạng thái kiểm tra:** (Biên dịch thành công / Đã chạy test / Cần Owner test trên phần cứng thực tế)
- **Đề xuất bước tiếp theo:** (Ví dụ: Sẵn sàng để Owner kiểm tra trên `VD_dev` trước khi merge vào `main`)
