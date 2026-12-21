package org.fitlink.watch;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.graphics.Insets;
import android.location.LocationManager;
import android.os.Build;
import android.provider.Settings;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

/**
 * Runtime Android 9 (API 28) through Android 17 (API 37) platform helper.
 *
 * Keeps all newer-SDK APIs behind strict Build.VERSION.SDK_INT guards so a single
 * APK/AAB runs cleanly from Android 9 up through Android 17 large-screen, foldable,
 * desktop windowing, App Bubble, and mandatory edge-to-edge environments.
 */
public final class FitLinkSystemHelper {
    private static final String TAG = "FitLinkSystemHelper";

    private FitLinkSystemHelper() {}

    public static int getApiLevel() {
        return Build.VERSION.SDK_INT;
    }

    /**
     * Returns true ONLY on Android 9–11 (API 28–30) when system Location Services are disabled.
     * On Android 9–11, BLE scanning requires Location Services in addition to ACCESS_FINE_LOCATION.
     * Android 12+ (API 31+) uses BLUETOOTH_SCAN with neverForLocation, so Location is not needed.
     */
    public static boolean isLegacyBleLocationRequired(Context context) {
        if (context == null || Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            return false;
        }
        try {
            LocationManager lm = (LocationManager) context.getSystemService(Context.LOCATION_SERVICE);
            if (lm == null) {
                return false;
            }
            return !lm.isLocationEnabled();
        } catch (Throwable t) {
            Log.w(TAG, "Unable to query LocationManager state", t);
            return false;
        }
    }

    /**
     * Opens system Location settings safely (used on Android 9–11 when Location is off for BLE scans).
     */
    public static void openLocationSettings(Context context) {
        if (context == null) {
            return;
        }
        try {
            Intent intent = new Intent(Settings.ACTION_LOCATION_SOURCE_SETTINGS);
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(intent);
        } catch (Throwable t) {
            Log.w(TAG, "Unable to open Location settings", t);
        }
    }

    /**
     * Returns overlapping system-bar + display-cutout insets in density-independent pixels (DIPs)
     * as a 4-element array: { top, bottom, left, right }.
     *
     * Computes actual overlap against android.R.id.content so:
     *  - On Android 15–17 (mandatory edge-to-edge), returns exact top/bottom/left/right safe padding.
     *  - On Android 9–14 (classic non-edge-to-edge), returns 0 where the window is already inset.
     *  - In Android 17 multi-window, desktop windowing, or floating App Bubbles, automatically adapts
     *    to 0 on edges that do not overlap system bars or cutouts.
     */
    @SuppressWarnings("deprecation")
    public static int[] getSafeAreaInsetsDp(Context context) {
        int[] zero = new int[] { 0, 0, 0, 0 };
        if (!(context instanceof Activity)) {
            return zero;
        }
        Activity activity = (Activity) context;
        try {
            Window window = activity.getWindow();
            if (window == null) {
                return zero;
            }
            View decor = window.getDecorView();
            if (decor == null) {
                return zero;
            }
            WindowInsets rootInsets = decor.getRootWindowInsets();
            if (rootInsets == null) {
                return zero;
            }

            int rawTopPx;
            int rawBottomPx;
            int rawLeftPx;
            int rawRightPx;

            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                Insets bars = rootInsets.getInsets(
                        WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout()
                );
                rawTopPx = bars.top;
                rawBottomPx = bars.bottom;
                rawLeftPx = bars.left;
                rawRightPx = bars.right;
            } else {
                rawTopPx = rootInsets.getSystemWindowInsetTop();
                rawBottomPx = rootInsets.getSystemWindowInsetBottom();
                rawLeftPx = rootInsets.getSystemWindowInsetLeft();
                rawRightPx = rootInsets.getSystemWindowInsetRight();
                DisplayCutout cutout = rootInsets.getDisplayCutout();
                if (cutout != null) {
                    rawTopPx = Math.max(rawTopPx, cutout.getSafeInsetTop());
                    rawBottomPx = Math.max(rawBottomPx, cutout.getSafeInsetBottom());
                    rawLeftPx = Math.max(rawLeftPx, cutout.getSafeInsetLeft());
                    rawRightPx = Math.max(rawRightPx, cutout.getSafeInsetRight());
                }
            }

            // Subtract any inset already consumed by PhoneWindow around android.R.id.content
            // so Android 9–14 never double-pads while Android 15–17 edge-to-edge gets exact insets.
            View content = window.findViewById(android.R.id.content);
            int overlapTopPx = rawTopPx;
            int overlapBottomPx = rawBottomPx;
            int overlapLeftPx = rawLeftPx;
            int overlapRightPx = rawRightPx;

            if (content != null && decor.getWidth() > 0 && decor.getHeight() > 0
                    && content.getWidth() > 0 && content.getHeight() > 0) {
                int[] contentLoc = new int[2];
                content.getLocationInWindow(contentLoc);
                int alreadyLeft = Math.max(0, contentLoc[0]);
                int alreadyTop = Math.max(0, contentLoc[1]);
                int alreadyRight = Math.max(0, decor.getWidth() - (contentLoc[0] + content.getWidth()));
                int alreadyBottom = Math.max(0, decor.getHeight() - (contentLoc[1] + content.getHeight()));

                overlapTopPx = Math.max(0, rawTopPx - alreadyTop);
                overlapBottomPx = Math.max(0, rawBottomPx - alreadyBottom);
                overlapLeftPx = Math.max(0, rawLeftPx - alreadyLeft);
                overlapRightPx = Math.max(0, rawRightPx - alreadyRight);
            } else if (Build.VERSION.SDK_INT < 35) {
                // Before layout completes on Android 9–14, avoid flashing spurious top/bottom padding
                return zero;
            }

            float density = activity.getResources().getDisplayMetrics().density;
            if (density <= 0f) {
                density = 1f;
            }

            return new int[] {
                    Math.round(overlapTopPx / density),
                    Math.round(overlapBottomPx / density),
                    Math.round(overlapLeftPx / density),
                    Math.round(overlapRightPx / density)
            };
        } catch (Throwable t) {
            Log.w(TAG, "Unable to compute safe area insets", t);
            return zero;
        }
    }

    /**
     * Synchronizes Android status bar and navigation bar icon contrast (and bar background
     * color on Android 9–14) with FitLink's active light/dark theme.
     */
    @SuppressWarnings("deprecation")
    public static void applySystemBarAppearance(final Context context,
                                                final boolean darkTheme,
                                                final int barColorArgb) {
        if (!(context instanceof Activity)) {
            return;
        }
        final Activity activity = (Activity) context;
        try {
            activity.runOnUiThread(new Runnable() {
                @Override
                public void run() {
                    try {
                        Window window = activity.getWindow();
                        if (window == null) {
                            return;
                        }
                        View decor = window.getDecorView();
                        if (decor == null) {
                            return;
                        }

                        // On Android 9–14 (API 28–34), color the system bars to match our surface.
                        // On Android 15+ (API 35+), edge-to-edge makes system bars transparent and
                        // QML draws the surface color directly behind the safe-area insets.
                        if (Build.VERSION.SDK_INT < 35) {
                            window.setStatusBarColor(barColorArgb);
                            window.setNavigationBarColor(barColorArgb);
                        }

                        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                            WindowInsetsController controller = window.getInsetsController();
                            if (controller != null) {
                                int mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
                                        | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
                                int appearance = darkTheme ? 0 : mask;
                                controller.setSystemBarsAppearance(appearance, mask);
                            }
                        } else {
                            int flags = decor.getSystemUiVisibility();
                            int lightFlags = View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
                                    | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
                            if (darkTheme) {
                                flags &= ~lightFlags;
                            } else {
                                flags |= lightFlags;
                            }
                            decor.setSystemUiVisibility(flags);
                        }
                    } catch (Throwable inner) {
                        Log.w(TAG, "Unable to update system bar appearance", inner);
                    }
                }
            });
        } catch (Throwable t) {
            Log.w(TAG, "Unable to schedule system bar appearance update", t);
        }
    }

    /**
     * Reads the Material You dynamic system accent color on Android 12+ (API 31+).
     * Returns 0 on Android 9–11 (API 28–30) so ThemeManager falls back to its built-in accent.
     */
    public static int resolveMaterialYouAccentArgb(Context context, boolean darkTheme) {
        if (context == null || Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
            return 0;
        }
        try {
            int resId = darkTheme
                    ? android.R.color.system_accent1_300
                    : android.R.color.system_accent1_600;
            return context.getColor(resId);
        } catch (Throwable t) {
            Log.w(TAG, "Unable to read Material You dynamic accent", t);
            return 0;
        }
    }
}
