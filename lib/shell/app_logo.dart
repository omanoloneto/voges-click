import 'package:flutter/material.dart';

class AppLogo extends StatelessWidget {
  const AppLogo({this.size = 24, this.outlined = false, super.key});

  final double size;

  /// Light outline so the icon does not vanish against the purple band.
  final bool outlined;

  @override
  Widget build(BuildContext context) {
    final logo = Image.asset(
      'assets/icon/icon_rounded.png',
      width: size,
      height: size,
      cacheWidth: (size * MediaQuery.devicePixelRatioOf(context)).ceil(),
      filterQuality: FilterQuality.high,
      semanticLabel: 'Voges Click',
    );
    if (!outlined) return logo;
    return DecoratedBox(
      position: DecorationPosition.foreground,
      decoration: BoxDecoration(
        borderRadius: BorderRadius.circular(size * 0.24),
        border: Border.all(color: const Color(0xB3FFFFFF)),
      ),
      child: logo,
    );
  }
}
