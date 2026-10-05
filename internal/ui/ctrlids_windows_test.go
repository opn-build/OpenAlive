//go:build windows

package ui

import (
	"os"
	"path/filepath"
	"runtime"
	"testing"
	"unsafe"

	"golang.org/x/sys/windows"

	"github.com/tailscale/walk"
	. "github.com/tailscale/walk/declarative"
	"github.com/tailscale/win"
)

func init() { runtime.LockOSThread() } // walk's UI thread is the main thread

var uiCalls = make(chan func())

// TestMain keeps the main thread serving onUI calls while the tests run on
// their own goroutines.
func TestMain(m *testing.M) {
	if err := activateCommonControlsV6(); err != nil {
		panic(err)
	}
	if _, err := walk.InitApp(); err != nil {
		panic(err)
	}
	done := make(chan int)
	go func() { done <- m.Run() }()
	for {
		select {
		case f := <-uiCalls:
			f()
		case code := <-done:
			os.Exit(code)
		}
	}
}

// activateCommonControlsV6 activates the app manifest for this thread. The
// test binary has no embedded manifest, so without it comctl32 v5 is loaded
// and walk's InitCommonControlsEx fails. Run the test exe from this package's
// directory (go test does) so the manifest path resolves.
func activateCommonControlsV6() error {
	path, err := filepath.Abs(filepath.Join("..", "..", "assets", "app.manifest"))
	if err != nil {
		return err
	}
	src, _ := windows.UTF16PtrFromString(path)
	ctx := struct {
		cbSize                 uint32
		dwFlags                uint32
		lpSource               *uint16
		wProcessorArchitecture uint16
		wLangID                uint16
		lpAssemblyDirectory    *uint16
		lpResourceName         *uint16
		lpApplicationName      *uint16
		hModule                uintptr
	}{lpSource: src}
	ctx.cbSize = uint32(unsafe.Sizeof(ctx))
	k32 := windows.NewLazySystemDLL("kernel32.dll")
	h, _, err := k32.NewProc("CreateActCtxW").Call(uintptr(unsafe.Pointer(&ctx)))
	if h == uintptr(windows.InvalidHandle) {
		return err
	}
	var cookie uintptr
	if r, _, err := k32.NewProc("ActivateActCtx").Call(h, uintptr(unsafe.Pointer(&cookie))); r == 0 {
		return err
	}
	return nil
}

// onUI runs f on walk's UI thread and waits for it.
func onUI(f func()) {
	finished := make(chan struct{})
	uiCalls <- func() { defer close(finished); f() }
	<-finished
}

// A click on a checkbox inside a tab page must reach its OnClicked handler.
// Containers route WM_COMMAND through GetDlgItem(control ID), so widgets left
// with ID 0 never see BN_CLICKED.
func TestCheckBoxInTabPageReceivesClicks(t *testing.T) {
	var mw *walk.MainWindow
	var tw *walk.TabWidget
	var first, second *walk.CheckBox
	var firstClicks, secondClicks int
	var createErr error
	onUI(func() {
		createErr = (MainWindow{
			AssignTo: &mw,
			Layout:   VBox{},
			Children: []Widget{
				TabWidget{AssignTo: &tw, Pages: []TabPage{{
					Title:  "page",
					Layout: VBox{},
					Children: []Widget{
						GroupBox{Layout: HBox{}, Children: []Widget{
							CheckBox{AssignTo: &first, Text: "first", OnClicked: func() { firstClicks++ }},
							CheckBox{AssignTo: &second, Text: "second", OnClicked: func() { secondClicks++ }},
						}},
					},
				}}},
			},
		}).Create()
		if createErr != nil {
			return
		}
		defer mw.Dispose()

		assignTabPageCtrlIDs(tw)

		click := func(cb *walk.CheckBox) {
			id := uint16(win.GetWindowLong(cb.Handle(), win.GWL_ID))
			wParam := uintptr(id) | uintptr(win.BN_CLICKED)<<16
			win.SendMessage(win.GetParent(cb.Handle()), win.WM_COMMAND, wParam, uintptr(cb.Handle()))
		}
		click(second)
		click(first)
	})
	if createErr != nil {
		t.Fatal(createErr)
	}

	if firstClicks != 1 || secondClicks != 1 {
		t.Errorf("clicks: first=%d second=%d, want 1 and 1", firstClicks, secondClicks)
	}
}
