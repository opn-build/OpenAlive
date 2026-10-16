//go:build windows

package update

import (
	"errors"
	"fmt"
	"unsafe"

	"golang.org/x/sys/windows"
)

// WinHTTP instead of net/http: the system stack handles TLS, certificates
// and the corporate proxy, and the exe does not grow by Go's TLS/HTTP code.
var (
	winhttp               = windows.NewLazySystemDLL("winhttp.dll")
	procOpen              = winhttp.NewProc("WinHttpOpen")
	procSetTimeouts       = winhttp.NewProc("WinHttpSetTimeouts")
	procConnect           = winhttp.NewProc("WinHttpConnect")
	procOpenRequest       = winhttp.NewProc("WinHttpOpenRequest")
	procAddRequestHeaders = winhttp.NewProc("WinHttpAddRequestHeaders")
	procSendRequest       = winhttp.NewProc("WinHttpSendRequest")
	procReceiveResponse   = winhttp.NewProc("WinHttpReceiveResponse")
	procQueryHeaders      = winhttp.NewProc("WinHttpQueryHeaders")
	procReadData          = winhttp.NewProc("WinHttpReadData")
	procCloseHandle       = winhttp.NewProc("WinHttpCloseHandle")
)

const (
	accessTypeAutomaticProxy = 4 // WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY (Windows 8.1+)
	flagSecure               = 0x00800000
	addReqFlagAdd            = 0x20000000
	queryStatusCode          = 19
	queryFlagNumber          = 0x20000000
	timeoutMs                = 15000

	apiHost = "api.github.com"
	apiPath = "/repos/opn-build/OpenAlive/releases/latest"
	apiPort = 443
)

// Fetch performs one HTTPS GET of LatestURL and returns the response body.
func Fetch(userAgent string) ([]byte, error) {
	session, err := call(procOpen, str(userAgent), accessTypeAutomaticProxy, 0, 0, 0)
	if err != nil {
		return nil, err
	}
	defer procCloseHandle.Call(session)
	if _, err := call(procSetTimeouts, session, timeoutMs, timeoutMs, timeoutMs, timeoutMs); err != nil {
		return nil, err
	}

	conn, err := call(procConnect, session, str(apiHost), apiPort, 0)
	if err != nil {
		return nil, err
	}
	defer procCloseHandle.Call(conn)

	req, err := call(procOpenRequest, conn, str("GET"), str(apiPath), 0, 0, 0, flagSecure)
	if err != nil {
		return nil, err
	}
	defer procCloseHandle.Call(req)

	hdr := "Accept: application/vnd.github+json"
	if _, err := call(procAddRequestHeaders, req, str(hdr), uintptr(len(hdr)), addReqFlagAdd); err != nil {
		return nil, err
	}
	if _, err := call(procSendRequest, req, 0, 0, 0, 0, 0, 0); err != nil {
		return nil, err
	}
	if _, err := call(procReceiveResponse, req, 0); err != nil {
		return nil, err
	}

	var status, size uint32 = 0, 4
	if _, err := call(procQueryHeaders, req, queryStatusCode|queryFlagNumber, 0,
		uintptr(unsafe.Pointer(&status)), uintptr(unsafe.Pointer(&size)), 0); err != nil {
		return nil, err
	}
	if status != 200 {
		return nil, fmt.Errorf("update: HTTP %d", status)
	}

	var body []byte
	buf := make([]byte, 8<<10)
	for {
		var n uint32
		if _, err := call(procReadData, req, uintptr(unsafe.Pointer(&buf[0])), uintptr(len(buf)),
			uintptr(unsafe.Pointer(&n))); err != nil {
			return nil, err
		}
		if n == 0 {
			return body, nil
		}
		body = append(body, buf[:n]...)
		if len(body) > maxBody {
			return nil, errors.New("update: response too large")
		}
	}
}

// call invokes a WinHTTP proc; every one used here signals failure by
// returning 0 (FALSE or a NULL handle).
func call(p *windows.LazyProc, args ...uintptr) (uintptr, error) {
	r, _, err := p.Call(args...)
	if r == 0 {
		return 0, fmt.Errorf("update: %s: %w", p.Name, err)
	}
	return r, nil
}

func str(s string) uintptr {
	p, _ := windows.UTF16PtrFromString(s)
	return uintptr(unsafe.Pointer(p))
}
